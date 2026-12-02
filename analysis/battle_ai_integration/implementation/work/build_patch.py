"""Build only the three reviewed replacement files from exact original inputs.

No ROM, ARM9, NARC, SDK boot flag, or authentication check is modified here.
Run after compiling addon.elf. Output is an explicitly untested-in-game build.
"""
from pathlib import Path
import argparse, hashlib, json, struct
from ndspy.codeCompression import compress, decompress
from elf32 import ELF
from native_hooks import patch_native

ROOT=Path(__file__).resolve().parent
EXPECTED={
 'overlay9_167':'b98f90491677416172fb088809ff65869aee5db71ef1e40b7e23830f4e084f50',
 'overlay9_170':'9a5af71160aa7fd2285666b7196c23336ad750608593e4449b39a7315352b8a1',
 'y9.bin':'7291fe0c9c59d47921f4dbb4d09762bd6913a16f3edb3a0ac5c457793ba06cd9',
 'arm9.bin':'7e1b1c0482aafa9ac085b05ecb771f81b79c9e2f047cf71d10319fe3f0ee2162'}
HOOKS=[(0x0219EE8C,0x0219F7EC,'wrap_complete_inputs'),
       (0x021B61AC,0x021B5538,'wrap_original_ai'),
       (0x021A1B3C,0x021BC32C,'appearance_shim'),
       (0x021A66F4,0x021A6794,'wrap_yawn'),
       (0x021B673C,0x021B638C,'wrap_replacement'),
       (0x021B671C,0x021B632C,'wrap_pivot_candidates')]
GUARD=0x02199FC4
def sha(data):return hashlib.sha256(data).hexdigest()
def bl(site,target):
    delta=target-site-4
    assert delta%2==0 and -(1<<22)<=delta<(1<<22)
    return struct.pack('<HH',0xF000|((delta>>12)&0x7FF),0xF800|((delta>>1)&0x7FF))
def entries(table):
    assert len(table)%32==0
    return [list(struct.unpack_from('<8I',table,o)) for o in range(0,len(table),32)]
def overlaps(records,ident,new_end=None):
    r=next(r for r in records if r[0]==ident);a=r[1];b=new_end or a+r[2]+r[3]
    return sorted(x[0] for x in records if x[0]!=ident and x[1]<b and a<x[1]+x[2]+x[3])
def build(input_dir,output_dir,elf_path):
    before={name:(input_dir/name).read_bytes() for name in EXPECTED}
    for name,expected in EXPECTED.items():
        if sha(before[name])!=expected:raise ValueError(f'Wrong input SHA-256: {name}')
    old_table=before['y9.bin'];table=bytearray(old_table);records=entries(table)
    assert len(records)==344
    rec={x[0]:x for x in records};elf=ELF(elf_path)
    for s in elf.sections:
        assert s['type'] not in [4,9] or s['size']==0,'Unresolved ELF relocations'
    guard=elf.section('.guard');assert guard['addr']==GUARD and guard['size']==60
    assert elf.symbols['original_base']['addr']==0x02199FDC
    old={i:bytes(decompress(before[f'overlay9_{i}'])) for i in [167,170]}
    assert len(old[167])==rec[167][2] and len(old[170])==rec[170][2]
    modified=bytearray(old[167]);base167=rec[167][1]
    assert modified[GUARD-base167:GUARD-base167+60]==b'\xff'*60
    modified[GUARD-base167:GUARD-base167+60]=guard['data']
    indices=[(((site+5)^((site+5)>>2))>>6)&7 for site,_,_ in HOOKS]
    assert sorted(indices)==list(range(2,8))
    hook_report=[];allowed=set(range(GUARD-base167,GUARD-base167+60))
    for site,target,name in HOOKS:
        off=site-base167;expected=bl(site,target);entry=elf.symbols['replacement_guard' if name=='wrap_replacement' else 'overlay_guard']['addr']&~1;replacement=bl(site,entry)
        assert old[167][off:off+4]==expected,hex(site)
        modified[off:off+4]=replacement;allowed.update(range(off,off+4))
        hook_report.append(dict(address=hex(site),decompressed_offset=hex(off),
          before=expected.hex(),after=replacement.hex(),original_target=hex(target),
          guard_entry=hex(entry),wrapper=name,wrapper_address=hex(elf.symbols[name]['addr'])))
    changed=[i for i,(a,b) in enumerate(zip(old[167],modified)) if a!=b]
    assert set(changed)<=allowed and len(modified)==len(old[167])
    # Materialize the old 32-byte BSS at its original address; append all new
    # allocated sections, including the new zero state. There is no BSS shift.
    base170=rec[170][1];addon_start=base170+rec[170][2]+rec[170][3]
    end=elf.symbols['__addon_end']['addr']
    assert addon_start==0x02182620 and end<0x02192A00
    extended=bytearray(end-base170);extended[:len(old[170])]=old[170]
    sections=[]
    for s in elf.sections:
        if not(s['flags']&2) or s['name']=='.guard':continue
        assert addon_start<=s['addr']<=s['addr']+s['size']<=end
        o=s['addr']-base170;extended[o:o+s['size']]=s['data']
        sections.append(dict(name=s['name'],address=hex(s['addr']),size=s['size']))
    native,native_report=patch_native(old[170],base170,elf)
    extended[:len(native)]=native
    assert extended[len(old[170]):addon_start-base170]==bytes(32)
    original_overlap=overlaps(records,170);new_overlap=overlaps(records,170,end)
    assert original_overlap==new_overlap==[11,36,70,337]
    after={};outputs={167:bytes(modified),170:bytes(extended)};overlay_info=[]
    for i in [167,170]:
        data=bytes(compress(outputs[i]));assert bytes(decompress(data))==outputs[i]
        assert len(data)<len(outputs[i])
        r=rec[i].copy();r[2]=len(outputs[i]);r[3]=rec[i][3] if i==167 else 0
        # Preserve BOTH compressed and verifyHash flags. Normal cartridge boot
        # indicator1 follows native SDK's existing no-authentication branch.
        # Other boot modes still run the unchanged verification and may reject
        # this modified image. No digest bypass is introduced.
        assert r[7]>>24==3
        r[7]=(r[7]&0xFF000000)|len(data)
        off=32*i;assert rec[i][0]==i
        table[off:off+32]=struct.pack('<8I',*r)
        after[f'overlay9_{i}']=data
        overlay_info.append(dict(id=i,ram_address=hex(r[1]),
          compressed_size_before=len(before[f'overlay9_{i}']),compressed_size_after=len(data),
          ram_size_before=rec[i][2],ram_size_after=r[2],bss_before=rec[i][3],bss_after=r[3],
          static_initializer_start=hex(r[4]),static_initializer_end=hex(r[5]),
          decompressed_sha256_before=sha(old[i]),decompressed_sha256_after=sha(outputs[i]),
          header_before=[hex(v) for v in rec[i]],header_after=[hex(v) for v in r]))
    after['y9.bin']=bytes(table)
    allowed_y9={32*167+o for o in range(28,31)}|{32*170+o for o in range(8,16)}|{32*170+o for o in range(28,31)}
    y9_changes=[i for i,(a,b) in enumerate(zip(old_table,table)) if a!=b]
    assert set(y9_changes)<=allowed_y9
    output_dir.mkdir(parents=True,exist_ok=True)
    for name,data in after.items():
        (output_dir/'patched').mkdir(exist_ok=True);(output_dir/'restore').mkdir(exist_ok=True)
        (output_dir/'patched'/name).write_bytes(data)
        (output_dir/'restore'/name).write_bytes(before[name])
    report=dict(build='BW2_SHIN_R10_ACTIVATION_ENCORE_TEST_2026-10-23',gameplay_tested=False,
      source_commit='a7a9b1361e55aaa5afed6b5d14b5e7bd44002179',
      elf_sha256=sha(elf_path.read_bytes()),
      files=[dict(name=n,size_before=len(before[n]),size_after=len(b),
        sha256_before=sha(before[n]),sha256_after=sha(b)) for n,b in after.items()],
      hooks=hook_report,guard=dict(address=hex(GUARD),decompressed_offset=hex(GUARD-base167),
        size=60,sha256=sha(guard['data'])),
      overlay167_changed_bytes=len(changed),overlay167_allowed_edit_bytes=len(allowed),
      overlay170_native_hooks=native_report,old_bss_materialized_bytes=32,
      addon_start=hex(addon_start),addon_end=hex(end),addon_size=end-addon_start,
      sections=sections,diagnostics=dict(address=hex(elf.symbols['shin_diag']['addr']),size=elf.symbols['shin_diag']['size']),
      overlays=overlay_info,y9_changed_offsets=[hex(o) for o in y9_changes],
      overlay170_overlaps_before=original_overlap,overlay170_overlaps_after=new_overlap,
      compressed_roundtrip=True,arm9_sha256_unchanged=sha(before['arm9.bin']),
      boot_policy='SDK flags 0x03 and original digest checks preserved; native boot indicator1 path. Other boot/authenticated modes unsupported.',
      narc_policy='No NARC is changed or supplied for replacement.')
    (output_dir/'patch_manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
    return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input',type=Path,default=ROOT/'input/ftc')
    p.add_argument('--output',type=Path,default=ROOT.parent/'deliverables/BW2_Shin_TEST')
    p.add_argument('--elf',type=Path,default=ROOT/'addon.elf')
    a=p.parse_args();build(a.input,a.output,a.elf)
