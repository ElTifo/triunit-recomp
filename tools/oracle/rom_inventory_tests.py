"""Small synthetic fixtures for the physical ROM and trace checks."""
import struct
import unittest
import sys
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))

from tools.mk2 import coverage
from tools.oracle import rom_inventory as inventory, rom_regions
from tools.quality import run as q


class RomInventoryTests(unittest.TestCase):
    def test_new_match_tapes_have_separate_requests_and_releases(self):
        from tools.oracle import verify_candidates as v
        tapes=[]
        for name in ('mirror','rush'):
            frames=[f for seq in v.match_pulses(name) for f in seq]
            keys=v.match_buttons(':IN2',name)
            frames.extend(f for _,_,_,seq in keys for f in seq)
            frames.sort()
            self.assertEqual(len(frames),105)
            self.assertTrue(all(b-a>=4 for a,b in zip(frames,frames[1:])))
            self.assertLessEqual(frames[-1]+3,1202)
            tapes.append(v.match_controls('mk3',name))
        self.assertNotEqual(*tapes)

    def test_reader_snapshot_is_bound_to_its_probe_generation(self):
        from tools.oracle.verify_candidates import prior_probe
        row=dict(seconds=26,routes={'versus':'trace'},reader_set_sha256=inventory.PRE_SERVICE_READERS)
        self.assertTrue(prior_probe({'mk1':[row]},['versus'],26))
        self.assertFalse(prior_probe({'mk1':[row]},['versus'],27))
        row['reader_set_sha256']='current'
        self.assertFalse(prior_probe({'mk1':[row]},['versus'],26))

    def test_service_points_require_every_register_in_order(self):
        from tools.oracle.mk1_service import compare
        points=[(10,16,*range(32)),(12,32,*range(32))]
        self.assertEqual(len(compare(points,points,{16})),64)
        for wrong in (points[:1],points[::-1],[points[0],(*points[1][:-1],99)]):
            with self.assertRaises(ValueError):
                compare(points,wrong,{16})
        with self.assertRaises(ValueError):
            compare(points,points,{48})

    def test_route_does_not_count_a_fetch_as_data_or_credit_a_bus_word(self):
        from tools.oracle.verify_candidates import observations, menu_controls
        left={'00000010','00000020','00000030','00000040'}
        self.assertEqual(observations(left,{'00000010'},left-{'00000040'},[(16,40)]),
                         dict(total=4,fetched=['00000010'],consumed=['00000020'],
                              bus_only=['00000030'],unseen=1))
        with self.assertRaises(ValueError):
            menu_controls('mk2','pricing',12)

    def test_consumption_intersects_the_candidate_word_only(self):
        from tools.oracle.verify_candidates import consumed_words
        self.assertEqual(consumed_words([0,16,32,48,64],[(16,24),(40,48),(56,64)]),{16,32,48})

    def test_compact_intervals_keep_the_reader_and_route_identity(self):
        from tools.oracle.verify_candidates import read_proof
        row=dict(missing=[],script_sha256='s',fetch_sha256='f',input_sha256='i',
                 byte_reads={'a':[[8,16],[32,48]],'b':[[16,24],[40,56]]})
        game=dict(program_sha256='p',routes={'x':row},reader_set_sha256='table')
        report=dict(games={'game':game},original_sha256='o',seconds_per_route=4)
        proof=read_proof(report,'game')
        self.assertEqual(proof['intervals'],[[8,24],[32,56]])
        row['byte_reads']['c']=row['byte_reads'].pop('b')
        self.assertNotEqual(read_proof(report,'game')['routes'],proof['routes'])
        row['missing']=[1]
        with self.assertRaises(ValueError):
            read_proof(report,'game')

    def test_irq_requires_vector_stack_cycles_and_exact_resume(self):
        from tools.oracle.verify_candidates import irq_proof
        vector,st=0xfffffea0,0x200010
        def check(entry,exit_row):
            trace='VECTOR '+' '.join(map(str,entry))+'\nRESUME '+' '.join(map(str,exit_row))
            return irq_proof(trace,1,{16:'CALL',32:'JUMP'},{vector:80},{96})
        entry=[1,16,48,5,256,st,vector,80,8,48,160,16,48,st,80,24,160,16,32]
        exit_row=[1,96,30,41,48,224,st]
        self.assertEqual(check(entry,exit_row)['events'][0]['irq'],'DI')
        for row in (entry,exit_row):
            for k in range(len(row)):
                row[k]^=1
                with self.assertRaises(ValueError):
                    check(entry,exit_row)
                row[k]^=1
        entry[1],entry[3],entry[4],entry[-1]=32,6,224,-1
        self.assertEqual(check(entry,exit_row)['events'][0]['resume_cycle'],41)
        with self.assertRaises(ValueError):
            irq_proof('',1,{},{},set())

    def test_original_controls_require_the_full_count_from_the_port_checks(self):
        from tools.oracle.verify_candidates import checked_tape
        data = 'DCS_INPUT 1234 0 65519\nDCS_INPUT 2234 0 65535\n'
        self.assertEqual(len(checked_tape(data+'TAPE 2')),2)
        self.assertEqual(checked_tape(''),[])
        for bad in (data,data+'TAPE 1','TAPE 2',data.splitlines()[0]+'\nTAPE 2',
                    data.replace('2234','1234')+'TAPE 2',data.replace(' 0 ',' 1 ')+'TAPE 2',
                    data.replace('65535','65536')+'TAPE 2'):
            with self.assertRaises(ValueError):
                checked_tape(bad)

    def test_transfer_comparison_needs_exact_order_timing_and_full_boundary(self):
        from tools.oracle.verify_candidates import compare
        state=dict(cycle=20,pc=40,status=1,registers=list(range(31)))
        end=(20,40,1,*state['registers'])
        rows=[(4,1,2),(10,2,3),(20,3,4)]
        self.assertEqual(compare(rows,rows[:2],end,state),2)
        for bad in (rows[:1],rows[::-1],rows[:1]+[(9,2,3)],rows[:1]+[(10,3,2)],rows+[rows[0]]):
            with self.assertRaises(ValueError):
                compare(rows,bad,end,state)
        for k in range(len(end)):
            changed=list(end)
            changed[k]^=1
            with self.assertRaises(ValueError):
                compare(rows,rows,tuple(changed),state)

    def test_reader_lanes_exclude_unconsumed_bytes_and_unknown_sources(self):
        from tools.oracle.verify_candidates import byte_ranges
        from tools.oracle.rom_inventory import reader_form
        self.assertEqual(reader_form('MOVB *A3,A1'),('A3',-1))
        self.assertEqual(reader_form('MMFM A4,A1,A3,A6-A9'),('A4',-32))
        self.assertEqual(reader_form('MOVE *A3+,B2,1'),('A3',6))
        with self.assertRaises(ValueError):
            reader_form('MOVE A3,*B2+,1')
        a=inventory.offline_decode.BASE
        self.assertEqual(byte_ranges([(1,a,2),(1,a+16,3),(1,a+32,1)],{1},{1}),
                         {'00000001':[[a+8,a+40]]})
        for word in ((2,a,1),(1,a+1,2),(1,a,4)):
            with self.assertRaises(ValueError):
                byte_ranges([word],{1},{1})

    def test_observations_keep_variants_and_order_and_reject_stale_or_corrupt_data(self):
        from tools.oracle import rom_sweep as sweep
        from unittest.mock import patch
        traces = (({16,32},{48}),({(1,7,4),(1,7,8),(0,7,4)},{6:0xffffffff}))
        with patch.object(rom_regions,'factory_image',return_value=b'a') as seed:
            key = sweep.observation_key('mk2',4,'play',[])
            self.assertNotEqual(key,sweep.observation_key('mk2',5,'play',[]))
            self.assertNotEqual(key,sweep.observation_key('mk2',4,'play-down',[]))
            self.assertNotEqual(key,sweep.observation_key('mk2',4,'play',[{}]))
            seed.return_value=b'b'
            other = sweep.observation_key('mk2',4,'play',[])
        for evidence in (dict(runs=[(2,1,4,0)]),dict(commands={8,9},frames=[(3,4,5),(1,2,3),(3,4,5)])):
            blob=sweep.pack_observation(key,traces,evidence)
            self.assertEqual(sweep.unpack_observation(key,blob),(traces,evidence))
            self.assertIsNone(sweep.unpack_observation(other,blob))
            self.assertIsNone(sweep.unpack_observation(key,blob[:-1]))

    def test_u3_checks_cycle_pc_port_data_bank_and_both_boundaries(self):
        from tools.oracle.verify_u3 import EVENT,compare
        rows=[(10,1,0x2400,12,0,0),(15,2,0x2800,34,1,1),(20,3,0x2800,56,1,1)]
        pack=lambda events:b''.join(EVENT.pack(*r) for r in events)
        ref=pack(rows)
        result=compare(ref,ref,20)
        self.assertEqual((result['reads'],result['writes'],result['dac_writes']),(1,1,1))
        for k in range(6):
            changed=list(rows[1])
            changed[k]+=1
            with self.assertRaisesRegex(ValueError,'First U3 difference'):
                compare(ref,pack([rows[0],changed,rows[2]]),20)
        for bad in (ref[:-1],pack(rows[:-1]),pack(rows[1:]),pack(rows+[rows[0]])):
            for sides in ((bad,ref),(ref,bad)):
                with self.assertRaises(ValueError):
                    compare(*sides,20)
        with self.assertRaisesRegex(ValueError,'No active'):
            compare(ref,ref,15)

    def test_exgpc_saved_address_is_not_a_witnessed_fallthrough(self):
        a = inventory.offline_decode.BASE
        rows={a:(16,0,(),'EXGPC A7'),a+16:(16,0,(),'NOP')}
        result=inventory.tms_frontier('mk1',bytes(8),rows,{a:0},{a},set(),{'test':{a}},
                                      [(3,4,inventory.DATA)])
        self.assertEqual(result['observed'],[])
        self.assertEqual(result['candidates'][0]['possible_returns_after_exgpc'],[f'{a:08x}'])
        self.assertTrue(result['candidates'][0]['overlaps_data'])

    def test_disconnected_edge_trials_never_become_observations_or_admissions(self):
        base = inventory.offline_decode.BASE
        a,b,c,d,e = range(base,base+80,16)
        rows = {pc:(16,0,(0,),'NOP') for pc in (a,b,c,d,e)}
        rows[b] = (16,0,(0,),'EXGPC A7')
        rows[e] = (16,0,(0,),'DW')
        sites = {a:inventory.STOP,b:0,d:0}
        f = inventory.tms_frontier('mk1',bytes(16),rows,sites,{a},{c},{'test':{a}},[(5,6,inventory.DATA)])
        self.assertEqual([t['pc'] for t in f['observed']],[f'{a:08x}'])
        self.assertFalse(f['candidates'])
        extra = f['outside_routes']
        self.assertEqual((extra['targets'],extra['excluded']),(2,{'DW':1}))
        trial, = extra['trials']
        self.assertEqual(trial['possible_returns_after_exgpc'],[f'{b:08x}'])
        self.assertTrue(trial['overlaps_data'] and trial['also_read'])
        self.assertEqual(trial['trial']['status'],'partition')
        self.assertEqual(sites,{a:inventory.STOP,b:0,d:0})

    def test_dcs_commands_use_terminators_and_reject_crossing_the_next_record(self):
        from tools.oracle import rom_dcs
        # Two records followed by an aligned stream address.
        data=bytearray([1,0,0,0,1,1,0,0,18,1,0,0,0, 1,0,0,0,0])
        self.assertEqual(rom_dcs.scripts(data,{0,13},2),(18,[18]))
        for at,value in [(1,2),(4,255),(5,2),(8,16),(12,1),(17,7)]:
            bad=data.copy()
            bad[at]=value
            with self.assertRaises(ValueError):
                rom_dcs.scripts(bad,{0,13},2)

    def test_dcs_refills_check_both_boundaries_and_report_partial_tail(self):
        from tools.oracle.rom_dcs import check_frames
        index={100:[184,236,297]}
        trace=[(100,122,126),(100,126,132),(100,132,139)]
        result=check_frames(index,trace)
        self.assertEqual((result['payload_ranges_equal'],result['partial_at_stop']),(2,1))
        for bad in [(101,122,126),(100,120,126),(100,122,124),(100,126,122)]:
            with self.assertRaises(ValueError):
                check_frames(index,[bad,*trace])

    def test_dcs_bus_compares_order_timing_address_pc_value_and_horizon(self):
        from tools.oracle.verify_dcs import READ,compare
        rows=[(1,123,4,5),(2,0x400c00,6,7),(4,456,5,0)]
        original=b''.join(READ.pack(*r) for r in rows)
        def check(seq):
            return compare(original,''.join('BUS %d %d %d %d\n'%r for r in seq),4)
        self.assertEqual(check(rows)['compared_reads'],2)
        for i in range(4):
            row=list(rows[0])
            row[i]+=1
            with self.assertRaisesRegex(ValueError,'First difference'):
                check([tuple(row),*rows[1:]])
        for bad in (rows[:-1],rows[1:],rows[::-1],rows+[(3,123,4,5)]):
            with self.assertRaises(ValueError):
                check(bad)
        original+=READ.pack(3,123,4,5)
        with self.assertRaisesRegex(ValueError,'inside the comparison window'):
            check(rows)

    def test_dcs_dac_counts_values_and_boundary(self):
        from tools.oracle.verify_dcs import compare_dac
        native=dict(summary=dict(dac_ns=[1,3,4],dac_count=[1,2,1]),
                    records=[dict(samples=struct.pack('<4h',0,-32767,32767,2).hex())])
        frames=[(1,bytes(4)),(4,struct.pack('<3f',-1,1,0))]
        self.assertEqual(compare_dac(frames,native,4),dict(dac_samples=3,nonzero_dac_samples=2))
        for bad in (frames[:-1],[(1,bytes(8)),frames[1]],[(1,bytes(4)),(4,bytes(12))],
                    [(1,bytes(4)),(4,frames[1][1][:-1])]):
            with self.assertRaises(ValueError):
                compare_dac(bad,native,4)

    def test_speaker_checks_clock_cardinality_and_all_float_bits(self):
        from tools.oracle.verify_dcs import compare_speaker
        samples=bytes(960*4)+struct.pack('<f',0.25)
        capture=struct.pack('<QI',20_000_000,961)+samples
        text='SPEAKER '+samples.hex()+'\n'
        self.assertEqual(compare_speaker(capture,text,20_000_000)['speaker_samples'],961)
        for bad in (capture[:-1],capture+bytes(1),capture[1:],bytes(12)+samples):
            with self.assertRaises(ValueError):
                compare_speaker(bad,text,20_000_000)
        with self.assertRaisesRegex(ValueError,'sample 960'):
            compare_speaker(capture,text[:-3]+'00\n',20_000_000)
        with self.assertRaisesRegex(ValueError,'Incomplete native'):
            compare_speaker(capture,text[:-9],20_000_000)

    def test_dcs_stream_extents_use_all_local_sockets(self):
        from tools.oracle import rom_dcs
        for game,expected in [('mk2',(439,78192,3087019)),('mk3',(538,88997,4049970))]:
            folder=q.ROOT/'roms'/game
            chips=rom_regions.mapping(game)
            names=[c['path'] for c in chips if c['region']=='dcs']
            data=(folder/names[0]).read_bytes()
            facts={}
            spans,index=rom_dcs.stream_data(game,folder,chips,data,facts)
            self.assertEqual(set(spans),set(names))
            self.assertEqual((len(index),sum(map(len,index.values())),facts['stream_bytes']),expected)
            with self.assertRaises(ValueError):
                rom_dcs.format_tables(data[:0x3000]+bytes(20)+data[0x3014:])

    def test_missing_output_fails_even_if_every_remaining_file_matches(self):
        from tools.oracle.rom_sweep import check_file_set
        from tools.setup import mk3
        check_file_set('mk3',dict.fromkeys(mk3.ADSP_INCS))
        for game, files in [('mk2',{'mk2_first_fight.inc':b''}),
                            ('mk3',dict.fromkeys(mk3.ADSP_INCS[:-1]))]:
            with self.assertRaisesRegex(ValueError,'generated file set differs'):
                check_file_set(game,files)

    def test_replay_covers_variants_and_keeps_only_necessary_routes(self):
        from tools.oracle.rom_sweep import fetch_cover
        a,b,c=(0,1,2),(0,1,3),(1,1,2)
        routes={'old':({1,2},{a}), 'left':({1,3},{a,b}), 'right':({2},{c})}
        cover=fetch_cover(routes)
        self.assertEqual(cover['unique'],{'tms':3,'audio':3})
        self.assertEqual(cover['replay'],['left','right'])
        self.assertEqual(cover['by_route']['left']['exclusive_audio'],1)
        self.assertEqual(fetch_cover({'b':routes['left'],'a':routes['left']})['replay'],['a'])

    def test_frontier_stops_at_missing_code_and_separates_observed_from_static(self):
        from unittest.mock import patch
        graph={1:[2,3],2:[1,4],3:[4,5],4:[6],5:[7]}
        rows={p:(16,0,(),'NOP') for p in range(1,10)}
        sites={1:0,2:0,3:inventory.GUARDED,4:inventory.STOP,7:inventory.GUARDED,8:inventory.GUARDED}
        with patch.object(inventory.static_batch,'successors',side_effect=lambda rom,pc,*a,**kw:(graph.get(pc,()),None)):
            f=inventory.tms_frontier('mk1',bytes(8),rows,sites,{1,8,9},{4},{'a':{1,9},'b':{8}})
        self.assertEqual([e['pc'] for e in f['observed']],['00000009'])
        self.assertEqual(f['guards'][0]['seed_routes'],['b'])
        self.assertEqual(f['guards_without_path'],['00000007'])
        self.assertEqual(f['guard_candidates'][0]['pc'],'00000003')
        self.assertEqual([e['state'] for e in f['candidates']],['absent','stop'])
        self.assertEqual(f['candidates'][1]['static_path'],['00000001','00000002','00000004'])

    def test_picture_extents_require_adjacent_graphics_and_exclude_code(self):
        from tools.oracle.rom_mk1 import picture_tables, roms
        base = roms.BASE
        def picture(address):
            return struct.pack('<HHhhI',2,3,-1,2,address)
        first, second = picture(0x2000000), picture(0x2000024)
        data = first + second
        spans, info, descriptors = picture_tables(data,{},set(),{base+16,base+192},72)
        self.assertEqual(descriptors,{base,base+96})
        self.assertEqual(spans,[(0,12),(12,24)])
        self.assertEqual(info['observed_words'],1)
        self.assertFalse(picture_tables(data,{},set(),set(),71)[0])
        self.assertFalse(picture_tables(first+first,{},set(),set(),72)[0])
        self.assertFalse(picture_tables(data,{base:(16,)},{base},set(),72)[0])
        data = first + struct.pack('<I',base+224) + second + struct.pack('<HH',1,0)
        spans, info, _ = picture_tables(data,{},set(),set(),72)
        self.assertEqual(info['unresolved_palette_targets'],[f'{base+224:08x}'])
        self.assertNotIn((28,32),spans)
        spans, info, _ = picture_tables(data,{base+256:(16,)},{base+256},set(),72)
        self.assertEqual(info['palette_records'],1)
        self.assertIn((28,32),spans)

    def test_animation_records_follow_jump_and_share_frame(self):
        from tools.oracle.rom_mk1 import animation_tables, roms
        b = roms.BASE
        handlers = (0xffc86740,0xffc86760,0xffc86790,0xffc867e0,0xffc86830,0xffc86710)
        head = struct.pack('<9I',*handlers,b+224,b+288,b+528)
        body = struct.pack('<IH6I',3,7,6,b+800,b+528,1,b+288,0)
        data = head + body + struct.pack('<II',b+1024,0)
        def parse(data, sites=(b+800,), roots=()):
            return animation_tables(data,sites,{b+1024},{b+528,b+544},(b+192,b+224),(b,b+192),roots,())
        spans, info = parse(data)
        self.assertEqual(info['observed_words'],2)
        self.assertEqual(info['frames'],1)
        self.assertEqual(sum(e-a for a,e in spans),560)
        with self.assertRaisesRegex(ValueError,'callback'):
            parse(data,set())
        with self.assertRaisesRegex(ValueError,'pointer'):
            parse(data[:-2])
        with self.assertRaisesRegex(ValueError,'frame'):
            parse(data[:-4]+struct.pack('<II',2,0))
        with self.assertRaisesRegex(ValueError,'Overlapping'):
            parse(head+struct.pack('<IHI',3,0,0)+body[10:]+data[-8:],roots=(b+320,))
        with self.assertRaisesRegex(ValueError,'boundary'):
            parse(head[:-8]+struct.pack('<I',b+272)+head[-4:]+body)

    def test_layer_indices_palette_nibbles_and_boundaries(self):
        from tools.oracle.rom_mk1 import data_intervals, layer_tables, roms
        b = roms.BASE
        data = bytearray(192)
        struct.pack_into('<7I',data,12,b+2000,0,0,1,b+640,0,0xffffffff)
        struct.pack_into('<HHIH',data,40,2,3,0x2000000,0x6000)
        struct.pack_into('<5H',data,50,2,0,0,0x1000,0xffff)
        struct.pack_into('<HHHIII',data,80,5,6,1,b+400,b+320,b+800)
        struct.pack_into('<HHI',data,168,1,0,b+1344)
        def parse():
            return layer_tables(data,{b},{b+2000},{b+1376,b+800},36)
        spans, info = parse()
        self.assertEqual(info['observed_words'],1)
        self.assertEqual(info['palettes'],1)
        self.assertIn((b+1376,b+1408),spans)
        self.assertIn((b+320,b+400),spans)
        with self.assertRaisesRegex(ValueError,'overlaps code'):
            data_intervals(spans,{b+304:(48,)},{b+304})
        data[56] = 1
        with self.assertRaisesRegex(ValueError,'index'):
            parse()
        data[56] = 0
        data[58] = 0
        with self.assertRaisesRegex(ValueError,'extent'):
            parse()

    def test_jump_reads_only_count_bounded_generated_targets(self):
        from tools.oracle.rom_mk1 import indexed_tables, roms
        base = roms.BASE
        sites = {base+32:'RETS',base+48:f'MOVI {base:08X}h,A0',
                 base+96:'CALLA FFCE49B0h',base+144:'JUMP A0'}
        rows = {p:(48 if op.startswith(('MOVI','CALL')) else 16,None,None,op)
                for p,op in sites.items()}
        for p,operand in ((0xffd895c0,'9h'),(0xffcb4d60,'9h'),(0xffd89600,'4h'),
                          (0xffd8a930,'4h'),(0xffd89590,'X'),(0xffd8a900,'X'),(0xffd846b0,'FFD8A900h')):
            rows[p] = (16,None,None,'OP '+operand)
        for dest,expected in ((base+32,2),(base+16,0)):
            _,info = indexed_tables(struct.pack('<I',dest),rows,sites,{base,base+16,base+32})
            self.assertEqual(info['jump_observed_words'],expected)
            self.assertEqual(info['observed_words'],0)

    def test_packed_extent_counts_bits_and_rejects_invalid_tokens(self):
        from tools.oracle.rom_mk1 import packed_end
        header = struct.pack('<4H', 4, 1, 1, 3) + struct.pack('<HH', 1, 0)*4
        alphabet = bytes([3] + [0xf5]*4)
        # Two literals, then a two-byte copy (symbol zero, six one bits).
        data = header + alphabet*2 + (1 | 1<<9 | 63<<31).to_bytes(5, 'little')
        end = len(data)*8-3
        self.assertEqual(packed_end(data, 0, end), end)
        for index, value in ((0,3), (8,0), (25,0xe5), (25,0xf4), (25,0xf6)):
            bad = bytearray(data)
            bad[index] = value
            with self.assertRaises(ValueError):
                packed_end(bad, 0, end)
        with self.assertRaises(ValueError):
            packed_end(data, 0, end-1)

    def test_a7_return_is_relative_to_getpc_successor(self):
        from tools.oracle.rom_mk1 import stack_returns
        rows = {i*16:(16,None,None,asm) for i,asm in enumerate((
            'GETPC A7','ADDI 30h,A7','MOVE A7,-*A12,1','JUMP A1','MMFM A12,A7','EXGPC A7'))}
        result = stack_returns(rows,rows)
        self.assertEqual(result['targets_without_body'],[])
        self.assertEqual(result['pop_without_linear_successor'],['00000050'])
        self.assertEqual(stack_returns(rows,dict(list(rows.items())[:4]))['targets_without_body'],['00000040'])
        rows[16] = (16,None,None,'ADDI 20h,A7')
        with self.assertRaises(ValueError):
            stack_returns(rows,rows)

    def test_dcs_directory_checks_bounds_and_observed_entries(self):
        from tools.oracle import rom_dcs
        data = bytearray(0x4052)
        data[0x4040:0x4048] = bytes.fromhex('004048 00404e 0002')
        data[0x4048:0x404e] = bytes.fromhex('004050 ffffff')
        data[0x4050] = 1
        self.assertEqual(rom_dcs.directory(data)[3],{0x4050})
        partial = rom_dcs.check_reads(data,{0x4048,0x4049,0x4050})
        self.assertEqual(partial['resolved_headers'],0)
        full = rom_dcs.check_reads(data,set(range(0x4040,0x4052)))
        self.assertEqual((full['complete_slots'],full['observed_channels']),(2,1))
        for pos in (0x4047,0x4048,0x4050):
            invalid = data.copy()
            invalid[pos] ^= 1
            with self.assertRaises(ValueError):
                rom_dcs.directory(invalid)

    def test_script_calls_keep_the_return_across_channel_transfer(self):
        from tools.oracle.rom_mk1 import script_records
        handlers = [0xe75c,0xeb01,0xe425,0xe721,0xee32]
        data = bytes([0,0,4,3,1,0,0,0,0,0,4,128,0,2])
        self.assertEqual(script_records(data,int,[0],handlers),{0:3,3:1,4:6,10:3,13:1})
        with self.assertRaisesRegex(ValueError,'inside operand'):
            script_records(bytes([0,0,2,3]),int,[0],handlers)
        self.assertEqual(script_records(bytes([2,3]),int,[0],handlers),{0:1,1:1})
        with self.assertRaisesRegex(ValueError,'unproved dispatch'):
            script_records(bytes([63]),int,[0],handlers)

    def test_script_loop_exit_and_record_boundary(self):
        from tools.oracle.rom_mk1 import script_records
        handlers = [0xe36d,0xe6de,0xe62e]
        self.assertEqual(script_records(bytes([0,0,1,63]),int,[0],handlers),{0:2,2:1})
        self.assertEqual(script_records(bytes([0,2,1,2]),int,[0],handlers),{0:2,2:1,3:1})
        with self.assertRaisesRegex(ValueError,'crosses a bank'):
            script_records(bytes([0,0,1]),lambda p:p*2,[0],handlers)
        with self.assertRaisesRegex(ValueError,'without opener'):
            script_records(bytes([1]),int,[0],handlers)

    def test_effect_terminator_ignores_second_byte_and_stops_at_limit(self):
        from tools.oracle.rom_mk1 import effect_end
        data = bytes([3,1,255,2,4,255,8])
        self.assertEqual(effect_end(data,1,6,255),6)
        with self.assertRaisesRegex(ValueError,'Unterminated'):
            effect_end(data,1,5,255)

    def test_original_sample_runs(self):
        from tools.oracle.rom_mk1 import check_runs
        ranges = [(20,29),(40,42)]
        result = check_runs([(10,20,5,0),(15,40,3,1),(10,-1,0,0)],10,ranges)
        self.assertEqual(result,dict(descriptors_read=3,distinct_played=2,bus_reads=8,repeated_reads=1,complete_runs=1))
        for row in ((5,20,2,0),(11,20,1,0),(15,41,1,0),(15,40,3,0),(10,20,-1,0),(10,20,2,2)):
            with self.assertRaises(ValueError):
                check_runs([row],10,ranges)

    def test_u3_descriptors_use_exclusive_stop_and_bank(self):
        from tools.oracle.rom_mk1 import sample_spans
        record = struct.pack('>BHH',10,0x4002,0x4008)
        self.assertEqual(sample_spans(record,0,5,1),[(0x10002,0x10007)])
        for selector, first, limit in ((128,0x4002,0x4008),(0,0x3fff,0x4008),
                                       (0,0x4002,0x4003),(0,0x4000,0xc002)):
            with self.assertRaises(ValueError):
                sample_spans(struct.pack('>BHH',selector,first,limit),0,5,1)

    def test_rejections_after_dispatch(self):
        for condition, expected in [('true',0), ('false',inventory.STOP), ('flag',inventory.GUARDED)]:
            body = 'o.Block(1); if('+condition+') { go(); } else { o.Reject("stop"); }'
            self.assertEqual(inventory.mk3_body_state(body),expected)
        self.assertEqual(inventory.mk3_body_state('o.Block(2); o.Reject("branch");'),inventory.STOP)

    def test_unknown_lanes_overlap_and_rejections(self):
        chips = [dict(path=str(i), size=524288, region='maincpu', offset_bytes=i, stride_bytes=2)
                 for i in (0,1)] + [dict(path='audio',size=16,region='sound')]
        main = [(0,1,inventory.CODE),(3,4,inventory.DATA),(5,8,inventory.STOP),(8,10,inventory.CODE)]
        spans = {'audio':[(1,3,inventory.CODE),(1,6,inventory.DATA),(7,12,inventory.CANDIDATE),
                          (14,16,inventory.CODE)]}
        report = coverage.physical_inventory(chips,{'maincpu':main},spans)
        inventory.add_unknown_ranges(report,main,spans)
        self.assertEqual([r['unknown_ranges_half_open'] for r in report['roms'].values()],
                         [[[1,4],[5,524288]],[[0,1],[2,4],[5,524288]],[[0,1],[6,14]]])

    def test_audio_trace_rejects_invalid_or_incomplete_records(self):
        with q.scratch_tree() as (scratch,cleanup):
            def parse(fetch,reads,err=''):
                (scratch/'fetch').write_bytes(fetch)
                (scratch/'reads').write_bytes(reads)
                return rom_regions.audio_trace(scratch,'mk1','AUDIO 1 1',err)

            f, r = struct.pack('<III',1,4,1), struct.pack('<II',1,3)
            self.assertEqual(parse(f,r),({(1,4,1)},{1:3}))
            for args in [(f*2,r),(f,r*2),(f,struct.pack('<II',8192,1)),
                         (f,struct.pack('<II',1,0)),(f,r,'incomplete')]:
                with self.assertRaises(RuntimeError):
                    parse(*args)
        self.assertFalse(cleanup['exists_after'])


if __name__=='__main__':
    unittest.main()
