#!/usr/bin/env python3
"""Link the Clang ARM objects for this firmware on Macs without GNU Arm ld.

This intentionally supports only the static sections and relocations emitted by
this project's build. Unknown loadable sections or relocations are fatal.
"""
import struct as st
import sys
from pathlib import Path

FLASH, RAM = 0x08000000, 0x20000000
STACK_TOP = RAM + 96 * 1024


def align(n, boundary):
    return (n + boundary - 1) & -boundary


def string(table, offset):
    return table[offset:table.index(0, offset)].decode()


class Object:
    def __init__(self, path):
        raw = path.read_bytes()
        if raw[:6] != b'\x7fELF\x01\x01' or st.unpack_from('<2H', raw, 16) != (1, 40):
            raise ValueError(f'{path}: expected relocatable 32-bit little-endian ARM ELF')
        self.path = path
        self.raw = raw
        base = st.unpack_from('<I', raw, 32)[0]
        ent, count, names = st.unpack_from('<3H', raw, 46)
        self.sections = [st.unpack_from('<10I', raw, base + i * ent) for i in range(count)]
        names = self.contents(self.sections[names])
        self.names = [string(names, sec[0]) for sec in self.sections]
        symtab = next(sec for sec in self.sections if sec[1] == 2)
        strings = self.contents(self.sections[symtab[6]])
        self.symbols = [(string(strings, name), value, other >> 4, sec)
                        for name, value, _, other, _, sec in st.iter_unpack('<IIIBBH', self.contents(symtab))]
        self.addresses = {}

    def contents(self, sec):
        return self.raw[sec[4]:sec[4]+sec[5]]


def branch(buf, off, dest, place):
    hi, lo = st.unpack_from('<HH', buf, off)
    s = (hi >> 10) & 1
    i1, i2 = 1 ^ s ^ ((lo >> 13) & 1), 1 ^ s ^ ((lo >> 11) & 1)
    add = (s << 24) | (i1 << 23) | (i2 << 22) | ((hi & 1023) << 12) | ((lo & 2047) << 1)
    if s:
        add -= 1 << 25
    delta = (dest & ~1) + add - place
    if delta & 1 or not -(1 << 24) <= delta < (1 << 24):
        raise ValueError('Thumb branch out of range')
    s = (delta >> 24) & 1
    j1, j2 = 1 ^ s ^ ((delta >> 23) & 1), 1 ^ s ^ ((delta >> 22) & 1)
    st.pack_into('<HH', buf, off, (hi & 0xf800) | (s << 10) | ((delta >> 12) & 1023),
                 (lo & 0xd000) | (j1 << 13) | (j2 << 11) | ((delta >> 1) & 2047))


def link(paths, flash_limit=256*1024, save_gap=False):
    objects = [Object(p) for p in paths]
    flash, data = bytearray(), bytearray()
    bss = 0
    for prefix in ('.isr_vector', '.text', '.rodata', '.data', '.bss'):
        if prefix == '.text' and save_gap:
            if len(flash)>16*1024:
                raise ValueError('Vector table overlaps save sectors')
            flash.extend(b'\xff'*(48*1024-len(flash)))
        for obj in objects:
            for i, (sec, name) in enumerate(zip(obj.sections, obj.names)):
                if name != prefix and not name.startswith(prefix + '.'):
                    continue
                _, kind, flags, _, _, size, _, _, boundary, _ = sec
                if not flags & 2:
                    raise ValueError(f'{name}: expected allocated section')
                if kind == 8 and prefix == '.bss':
                    bss = align(bss, max(1, boundary))
                    obj.addresses[i] = (None, RAM + bss, 0)
                    bss += size
                    continue
                if kind != 1:
                    raise ValueError(f'{name}: unexpected section type')
                if prefix == '.data' and size:
                    raise ValueError('Fallback expects empty .data. Use GNU Arm toolchain for initialized RAM.')
                target = data if prefix == '.data' else flash
                offset = align(len(target), max(1, boundary))
                target.extend(bytes(offset - len(target)))
                obj.addresses[i] = (target, (RAM if target is data else FLASH) + offset, offset)
                target.extend(obj.contents(sec))
    bss = align(bss, 4)
    flash.extend(bytes(align(len(flash), 4)-len(flash)))
    if len(flash) > flash_limit or RAM+bss > STACK_TOP-4096:
        raise ValueError('Firmware exceeds STM32F401RE flash or RAM budget')
    symbols = dict(_stack_top=STACK_TOP,_sdata=RAM,_edata=RAM,_sbss=RAM,_ebss=RAM+bss,_sidata=FLASH+len(flash))
    for obj in objects:
        for i, sec in enumerate(obj.sections):
            if sec[2] & 2 and i not in obj.addresses and not obj.names[i].startswith(('.ARM.exidx', '.ARM.extab')):
                raise ValueError(f'{obj.path}: unexpected allocated section {obj.names[i]}')
        for name, value, bind, sec in obj.symbols:
            if bind == 1 and sec in obj.addresses:
                if name in symbols:
                    raise ValueError(f'Duplicate {name}')
                symbols[name] = obj.addresses[sec][1] + value
    for obj in objects:
        for sec in obj.sections:
            if sec[1] != 9 or sec[7] not in obj.addresses:
                continue
            buf, addr, offset = obj.addresses[sec[7]]
            for off, info in st.iter_unpack('<II', obj.contents(sec)):
                name, value, _, src = obj.symbols[info >> 8]
                dest = obj.addresses[src][1] + value if src in obj.addresses else symbols[name]
                typ = info & 255
                if typ == 2:  # ABS32
                    add = st.unpack_from('<I',buf,offset+off)[0]
                    st.pack_into('<I',buf,offset+off,(dest+add)&0xffffffff)
                elif typ in (10, 30):  # THM_CALL, THM_JUMP24
                    branch(buf,offset+off,dest,addr+off)
                else:
                    raise ValueError(f'{obj.path}: unsupported relocation {typ} for {name}')
    return flash, bss, symbols


def executable(flash, bss, symbols):
    # Two ELF LOAD segments with symbols for the debugger and programming tools.
    names = b'\0.text\0.bss\0.symtab\0.strtab\0.shstrtab\0'
    strings = bytearray(b'\0')
    syms = bytearray(16)
    for name, addr in sorted(symbols.items()):
        index = 1 if FLASH <= addr < FLASH+len(flash) else 2 if RAM <= addr < RAM+bss else 0xfff1
        syms.extend(st.pack('<IIIBBH',len(strings),addr,0,0x12 if index == 1 and addr & 1 else 0x10,0,index))
        strings.extend(name.encode()+b'\0')
    image = bytearray(256)
    image.extend(flash)
    symoff = len(image)
    image.extend(syms)
    stroff = len(image)
    image.extend(strings)
    nameoff = len(image)
    image.extend(names)
    shoff = align(len(image),4)
    image.extend(bytes(shoff-len(image)))
    sections = [(0,)*10, (1,1,6,FLASH,256,len(flash),0,0,256,0),
                (7,8,3,RAM,0,bss,0,0,4,0), (12,2,0,0,symoff,len(syms),4,1,4,16),
                (20,3,0,0,stroff,len(strings),0,0,1,0), (28,3,0,0,nameoff,len(names),0,0,1,0)]
    for row in sections:
        image.extend(st.pack('<10I',*row))
    st.pack_into('<16sHHIIIIIHHHHHH',image,0,b'\x7fELF\x01\x01\x01',2,40,1,symbols['Reset_Handler'],52,
                 shoff,0x05000200,52,32,2,40,len(sections),5)
    st.pack_into('<8I',image,52,1,256,FLASH,FLASH,len(flash),len(flash),5,256)
    st.pack_into('<8I',image,84,1,0,RAM,RAM,0,bss,6,256)
    return image


if __name__ == '__main__':
    args=sys.argv[1:]
    full_flash=args[0]=='--full-flash'
    stem,*paths = map(Path,args[1:] if full_flash else args)
    flash,bss,symbols = link(paths, (512 if full_flash else 256)*1024, save_gap=full_flash)
    assert st.unpack_from('<II',flash) == (STACK_TOP,symbols['Reset_Handler'])
    stem.with_suffix('.bin').write_bytes(flash)
    stem.with_suffix('.elf').write_bytes(executable(flash,bss,symbols))
    print(f'{len(flash)} bytes flash, {bss} bytes static RAM')
