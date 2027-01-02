"""MK1 background layer directories, image pointers and palette records."""
from tools.oracle.rom_mk1_pictures import data_intervals, table_base, table_reader


def layer_tables(rom, roots, sites, reads, video_bits):
    value = table_reader(rom)
    spans, layers, callbacks = set(), set(), set()
    for base in roots:
        # FFCBBCB0 reads six words, calls through the first long, then
        # consumes a variable number of layer pointers and offsets.
        callbacks.add(value(base+96))
        p = base+192
        while value(p) != 0xffffffff:
            if value(p) == 1:
                p += 32
            else:
                layers.add(value(p))
                p += 64
        spans.add((base,p+32))
    if not callbacks.issubset(sites):
        raise ValueError('Untranslated layer callback')

    images, slots = set(), set()
    count = 0
    for layer in layers:
        # FFCE35C0..FFCE38C0 reads dimensions, count and three bases.
        n = value(layer+32) & 0xffff
        first, graphics, colors = (value(layer+i) for i in (48,80,112))
        end = first+n*64
        if end >= layer or value(end) & 0xffff != 0xffff:
            raise ValueError('Invalid layer extent')
        spans.update(((layer,layer+144),(first,end+16)))
        count += n
        for p in range(first,end,64):
            # FFCE4080..FFCE4230 combines two nibbles for the palette
            # and scales the low twelve bits by the 80-bit image stride.
            flags = value(p+32) >> 16
            image = graphics+80*(flags & 0xfff)
            if image+80 > first:
                raise ValueError('Layer image index outside table')
            images.add(image)
            slots.add(colors+32*((flags >> 12)*16+(value(p) & 15)))
    for p in images:
        size, address = value(p), value(p+32)
        pixels = (size & 0xffff)*(size >> 16)
        if (not pixels or address%2 or address < 0x02000000
                or address+6*pixels > 0x02000000+video_bits or value(p+48) >> 16 != 0x6000):
            raise ValueError('Invalid layer graphics descriptor')
        spans.add((p,p+80))

    targets = {value(p) for p in slots}
    spans.update((p,p+32) for p in slots)
    unresolved = []
    for p in sorted(targets):
        length = value(p) & 0xffff
        end = p+16*(length+1)
        if 0 < length <= 64 and (end in targets or end in slots):
            spans.add((p,end))
        else:
            unresolved.append(f'{p:08x}')
    ordered = sorted(spans)
    if any(a < b for (_,b),(a,_) in zip(ordered,ordered[1:])):
        raise ValueError('Overlapping layer records')
    return ordered, dict(roots=len(roots), layers=len(layers), entries=count, images=len(images),
                         callbacks_bits=[f'{a:08x}' for a in sorted(callbacks)], palette_slots=len(slots),
                         palettes=len(targets)-len(unresolved), unresolved_palette_targets=unresolved,
                         observed_words=sum(p in reads for a,b in ordered for p in range(a,b,16)))


def layers(rom, rows, sites, reads, video_bits):
    roots = {table_base(rows,sites,pc,'MOVI','A0') for pc in
             (0xffc8f6f0,0xffc93850,0xffdb4840,0xffdbb7f0,0xffdcad00,0xffdcd500,0xffdd47d0)}
    roots.add(table_base(rows,sites,0xffdeb3b0,'MOVI','B0'))
    roots.add(table_base(rows,sites,0xffdeb3e0,'MOVI','B1'))
    # FFCA7CE0 and FFDD76A0 index longs up to the next independent base.
    directories = [(table_base(rows,sites,0xffca7cf0,'ADDI','A11'),table_base(rows,sites,0xffca42f0,'ADDI','A0')),
                   (table_base(rows,sites,0xffdd69e0,'MOVI','A1'),table_base(rows,sites,0xffdd6aa0,'MOVI','A1'))]
    value = table_reader(rom)
    for start, end in directories:
        if end <= start or (end-start)%32:
            raise ValueError('Invalid layer directory')
        roots.update(value(p) for p in range(start,end,32))
    spans, info = layer_tables(rom,roots,sites,reads,video_bits)
    info['observed_words'] += sum(p in reads for a,b in directories for p in range(a,b,16))
    return data_intervals(directories+spans,rows,sites), info
