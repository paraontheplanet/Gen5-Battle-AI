"""Check the candidate installer against layout fixtures with real components."""
from pathlib import Path
import json
import sys
from tempfile import TemporaryDirectory

DEV=Path(__file__).resolve().parent
CP03=DEV.parents[2]/'readonly/cp03'
sys.path.insert(0,str(CP03))
from verify_increment import cli, fixture, validate

PACKAGE=DEV/'release'
INSTALLER=PACKAGE/'pwt_battle_ai_candidate.py'
PROTECTED=CP03/'package/pwt_protected_setup.py'


def main():
    report={}
    config=json.loads((PACKAGE/'payload.json').read_text())
    for base,page in (('Emolga','cp06'),('Protected','edited')):
        with TemporaryDirectory(prefix='pwt-candidate-install-') as temp:
            root=Path(temp)
            source=root/'base.nds'
            output=root/'installed.nds'
            restored=root/'restored.nds'
            sets_id=fixture(source,CP03/'inputs',page)
            if base=='Protected':
                protected=root/'protected.nds'
                assert cli(PROTECTED,'apply',source,protected)[0]=='PASS protected setup'
                source=protected
            status,before=cli(INSTALLER,'check',source)
            assert status=='R16 Emolga: ready for battle AI candidate'
            assert cli(INSTALLER,'apply',source,output)[0]=='PASS battle AI candidate'
            status,after=cli(INSTALLER,'check',output)
            assert status=='R16 Emolga: battle AI candidate already applied'
            assert before['a256_sha256']==after['a256_sha256']
            cli(INSTALLER,'apply',output,root/'duplicate.nds',error='already applied')
            assert cli(INSTALLER,'restore',output,restored)[0]=='PASS exact original ROM restore'
            receipt=output.with_name(output.name+'.battle-ai-candidate-restore.json')
            report[base]=validate(source,output,restored,sets_id,receipt,config,None)
            assert not (root/'duplicate.nds').exists()
    (DEV/'regression/package_results.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS two layouts, edited a256 preservation and byte-exact restoration')

if __name__=='__main__':
    main()
