"""Authenticated TMS34010 decoding for reached PCs and aligned ROM inventory."""
import hashlib
from itertools import islice
import json
import os
import struct
import subprocess
import time
from tools.mk2 import generate_video_irq as generated
from tools.quality import run as quality

BASE = 0xff800000
END = 0x100000000
PROBE = generated.ROOT / 'docs/investigation/decoder-research'


def mk2_program():
    """MK2 L3.1 identity, read at call time (tests substitute a synthetic digest)."""
    return {'sha256': generated.PROGRAM_SHA256, 'size': END-BASE >> 3, 'base': BASE}


def authenticate(rom, program=None):
    """program: {'sha256', 'size', 'base'} of the TMS34010 image (default MK2 L3.1). Both pinned
    decoders map one image at BASE up to END, so other geometries reject."""
    program = program or mk2_program()
    if (program['base'] != BASE or program['size'] != END-BASE >> 3 or len(rom) != program['size']
            or hashlib.sha256(rom).hexdigest() != program['sha256']):
        raise ValueError('Unauthenticated L3.1 program' if program['sha256'] == generated.PROGRAM_SHA256
                         else 'Unauthenticated TMS34010 program')
    return program


def parse_row(rom, line, expected, *, aligned_scan=False):
    address, bits, flags, words, asm = line.split('\t')
    pc, width, flags = int(address, 16), int(bits, 16), int(flags, 16)
    raw = tuple(int(word, 16) for word in words.split())
    asm = asm.strip()
    truncated = aligned_scan and width == 0 and pc >= END - 64 and not flags and not asm
    if pc != expected or not (BASE <= pc < END) or (not truncated and
            (width not in (16, 32, 48, 80) or not asm)) or len(raw) * 16 != (width or 16):
        raise ValueError('Invalid offline decoder row')
    offset = (pc - BASE) // 8
    actual = tuple(int.from_bytes(rom[n:n+2], 'little') for n in range(offset, offset + len(raw)*2, 2))
    if offset + len(raw)*2 > len(rom) or raw != actual:
        raise ValueError('Decoded words differ from authenticated ROM')
    return width, flags, raw, asm


def binary_rows(rom, data):
    """Check each record against its position and bytes in the authenticated image."""
    header = struct.Struct('<IIH')
    words = {bits:struct.Struct('<'+'H'*(bits//16)) for bits in (16,32,48,80)}
    rows = {}
    pos = 0
    for offset in range(0,len(rom),2):
        if pos+header.size > len(data):
            raise ValueError('Incomplete aligned decoder header')
        pc, result, length = header.unpack_from(data,pos)
        pos += header.size
        bits = result & 0xffff
        truncated = result == 0 and pc >= END-64 and length == 0
        if pc != BASE+offset*8 or (not truncated and (bits not in words or not length)):
            raise ValueError('Invalid aligned decoder row')
        layout = words[bits or 16]
        start = pos+layout.size
        end = start+length
        if end > len(data) or data[pos:start] != rom[offset:offset+layout.size]:
            raise ValueError('Incomplete row or decoded words differ from authenticated ROM')
        asm = data[start:end].decode('ascii').strip()
        if not truncated and (not asm or '\n' in asm or '\t' in asm or '\r' in asm):
            raise ValueError('Invalid aligned decoder text')
        rows[pc] = bits, result & 0xffff0000, layout.unpack_from(data,pos), asm
        pos = end
    if pos != len(data):
        raise ValueError('Trailing aligned decoder output')
    return rows


def scan_aligned(rom, program=None):
    """Decode at every word boundary in one process. Width zero marks a truncated fetch."""
    program = authenticate(rom, program)
    from tools.setup import decoder as source_decoder
    inputs = source_decoder.inputs()
    cc = quality.DEFAULT_CC
    with quality.scratch_tree() as (scratch, cleanup):
        built = time.perf_counter()
        exe = source_decoder.tms34010(cc)   # compiled from the pinned sources, cached in generated/tools/
        compile_seconds = time.perf_counter() - built
        decoder_sha = quality.sha(exe)
        started = time.perf_counter()
        output = subprocess.run([str(exe), '--aligned-binary'], input=rom, capture_output=True, timeout=90)
        if output.returncode or output.stderr:
            raise ValueError('Aligned offline decoder failed: ' + repr(output.stderr[-300:]))
        rows = binary_rows(rom,output.stdout)
        decode_seconds = time.perf_counter() - started
    if cleanup['exists_after']:
        raise ValueError('Aligned offline decoder scratch retained')
    return rows, {'calls': 1, 'positions': len(rows), 'truncated': sum(not row[0] for row in rows.values()),
                  'program_sha256': program['sha256'], 'decoder_sha256': decoder_sha,
                  'decoder_inputs': inputs, 'compiler_sha256': quality.sha(cc), 'cleanup': cleanup,
                  'compile_seconds': compile_seconds, 'decode_seconds': decode_seconds}


def decode(rom,pcs,*,cache=None,batch_instructions=512,program=None):
    if type(batch_instructions) is not int or not 1<=batch_instructions<=8192:
        raise ValueError('Decoder batch must contain1..8192 instructions')
    authenticate(rom,program)
    wanted=tuple(pcs)
    if any(type(pc) is not int or pc&15 or not 0xff800000<=pc<=0xfffffff0 for pc in wanted):
        raise ValueError('Invalid reached PC')
    wanted=set(wanted)
    cached={} if cache is None else cache
    result={pc:cached[pc] for pc in wanted if pc in cached}
    wanted.difference_update(result)
    if not wanted:
        return result,dict(calls=0,decoded_rows=0,selected_rows=len(result),
                           cleanup=dict(created=False,exists_after=False))
    from tools.setup import decoder as source_decoder
    decoder=source_decoder.tms34010()   # pinned sources; same rows as the decoder that DECODER_SHA256 records
    proof={'calls':0,'decoded_rows':0,'selected_rows':0}
    with quality.scratch_tree() as (scratch,cleanup):
        proof['cleanup']=cleanup;image=scratch/'program.bin';image.write_bytes(rom)
        selected=iter(sorted(wanted))
        while wanted:
            if cache is None:
                batch=list(islice(selected,batch_instructions))
                start,count,request='--pcs',len(batch),''.join(f'{pc:08x}\n' for pc in batch)
            else:
                # Callers with an explicit cache also consume sequential read-ahead.
                pc=min(wanted)
                start,count,request=hex(pc),min(batch_instructions,max(1,(END-pc)//80)),None
            output=subprocess.run([str(decoder),str(image),hex(BASE),start,str(count)],
                                  input=request,capture_output=True,text=True,timeout=10)
            proof['calls']+=1
            if output.returncode or output.stderr.strip():raise ValueError('Offline decoder failed: '+output.stderr[-300:])
            lines=output.stdout.splitlines()
            if len(lines)!=count:raise ValueError('Incomplete offline decoder batch')
            for index,line in enumerate(lines):
                if cache is None:pc=batch[index]
                row = parse_row(rom, line, pc)
                proof['decoded_rows']+=1
                if cache is not None:cache[pc]=row
                if pc in wanted:
                    result[pc]=row
                    wanted.remove(pc)
                pc+=row[0]
    if cleanup['exists_after']:raise ValueError('Offline decoder scratch retained')
    proof['selected_rows']=len(result)
    return result,proof
