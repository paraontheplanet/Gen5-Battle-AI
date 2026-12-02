"""Guarded calls and VM command pointers in the original overlay170."""
import struct
NATIVE_HOOKS=[(0x02180DD0,bytes.fromhex('2bf02cf9'),'r17_type_shim'),
              (0x02181A08,bytes.fromhex('2af010fb'),'r17_type_shim'),
              (0x0217FDA0,bytes.fromhex('1cf08efb'),'prevention_create_shim'),
              (0x0218003C,bytes.fromhex('281c4430'),'prevention_score_shim'),
              (0x0217FF9A,bytes.fromhex('02f0cff8'),'sleep_begin_shim'),
              (0x02180BD2,bytes.fromhex('2bf05ffa'),'acrobatics_damage_shim'),
              (0x02180C1A,bytes.fromhex('2bf03bfa'),'acrobatics_damage_shim'),
              (0x02180FFE,bytes.fromhex('2bf049f8'),'acrobatics_damage_shim'),
              (0x02181AAE,bytes.fromhex('2af0f1fa'),'acrobatics_damage_shim'),
              (0x02181BFC,bytes.fromhex('2af04afa'),'acrobatics_damage_shim'),
              (0x02181C7E,bytes.fromhex('2af009fa'),'acrobatics_damage_shim'),
              (0x02182216,bytes.fromhex('29f03dff'),'acrobatics_damage_shim')]
POINTER_HOOKS=[(0x02182404,0x021805CD,'r10_score_command'),
               (0x0218249C,0x02180D6D,'sleep_basic_ability'),
               (0x0218248C,0x02180C65,'encore_speed_command'),
               (0x021824CC,0x02180F91,'substitute_attack_can_faint')]
def thumb_bl(site,target):
    delta=(target&~1)-site-4
    assert delta%2==0 and -(1<<22)<=delta<(1<<22)
    return struct.pack('<HH',0xF000|((delta>>12)&0x7FF),0xF800|((delta>>1)&0x7FF))
def patch_native(data,base,elf):
    data=bytearray(data);report=[]
    for site,before,name in NATIVE_HOOKS:
        if name not in elf.symbols:continue # Immutable earlier ELFs in comparisons.
        off=site-base;assert data[off:off+4]==before,(hex(site),data[off:off+4].hex())
        target=elf.symbols[name]['addr'];after=thumb_bl(site,target)
        data[off:off+4]=after
        report.append(dict(site=hex(site),before=before.hex(),after=after.hex(),symbol=name,target=hex(target)))
    for site,before,name in POINTER_HOOKS:
        if name not in elf.symbols:continue # Immutable earlier ELFs in comparisons.
        off=site-base;assert struct.unpack_from('<I',data,off)[0]==before
        target=elf.symbols[name]['addr'];struct.pack_into('<I',data,off,target)
        report.append(dict(site=hex(site),before=hex(before),after=hex(target),symbol=name,target=hex(target),kind='command_pointer'))
    if 'r17_ai_damage' in elf.symbols:
        # Opcodes 117..119 share this helper. Save Attack on the scratch
        # stack slot, keep the BattleMon pointer for Sp. Atk, then compare.
        site = 0x02181F04
        before = bytes.fromhex(
            '071c201c391c00f017f9082139f0f0fc201c391c00f010f90a2139f0e9fc031c0199281c3a1c0096')
        after = bytes.fromhex(
            '011c201c00f018f9071c082139f0f0fc0090381c0a2139f0ebfc031c0199281c009a0096c046c046')
        offset = site - base
        assert len(before) == len(after) and data[offset:offset+len(before)] == before
        data[offset:offset+len(after)] = after
        report.append(dict(site=hex(site), before=before.hex(), after=after.hex(),
                           kind='screen_stat_comparison'))
    return bytes(data),report
