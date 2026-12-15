"""Verify the two release APKs against the installed update channel."""
import hashlib,sys,subprocess as sp,zipfile,tempfile,re
from pathlib import Path
sdk=Path(sys.argv[1]).resolve()
releases=Path(sys.argv[2]).resolve()
bt=next(sdk.glob('build-tools/*/aapt2.exe')).parent
java=next(sdk.glob('jdk/*/bin/java.exe'))
signer=[java,'-jar',bt/'lib/apksigner.jar','verify','--print-certs']
def signature(path):
    report=sp.check_output([*signer,path]).decode('utf-8')
    return re.findall('certificate SHA-256 digest: ([a-f0-9]{64})',report)
for variant,abi,suffix in [('ARM64','arm64-v8a','.arm64'),('ARM32','armeabi-v7a','')]:
    name='COD-Zombies-Recompiled-Android-'+variant+'.apk'
    old=releases/'v0.3.21'/name
    new=(Path(sys.argv[3]).resolve() if len(sys.argv)>3 else releases/'v0.3.22')/name
    previous=sp.check_output([bt/'aapt2.exe','dump','badging',old]).decode('utf-8')
    assert "package: name='io.airportsource.codzrecompiled"+suffix+"' versionCode='20' versionName='0.3.21'" in previous
    original=signature(old)
    assert len(original)==1 and signature(new)==original
    meta=sp.check_output([bt/'aapt2.exe','dump','badging',new]).decode('utf-8')
    assert "package: name='io.airportsource.codzrecompiled"+suffix+"' versionCode='21' versionName='0.3.22'" in meta
    assert 'android.permission.REQUEST_INSTALL_PACKAGES' in meta
    assert new.stat().st_size<=64*1024*1024
    with zipfile.ZipFile(new) as z:
        assert [x for x in z.namelist() if x.endswith('.so')]==['lib/'+abi+'/libcodz.so']
        assert b'Java_org_codex_codz_nativearm32_HubReporter_identity' in z.read('lib/'+abi+'/libcodz.so')
        dex=z.read('classes.dex')
        for label in (b'Check Now',b'Install Update',b'installedLabel',b'MAP',b'Join LAN',b'Host Online',b'Community Hub',b'Server Browser',b'Updates',b'Play Solo',b'Base Game',b'Create account',b'Create another account',b'Sign out',b'Check for Updates',b'Game Settings'):
            assert label in dex, label
        for obsolete in (b'Only Arsenal 10 rooms',b'Sign in / Register',b'Private testing only',b'github_pat_',b'Forget access',b'Save & check',b'HUB- code',b'Transfer code',b'/api/transfer',b'/api/enroll',b'CODZ/proof/2/',b'Keep this account offline'):
            assert obsolete not in dex, obsolete
        for s in [b'codzrecompiled.win',b'ReleaseUpdates;',b'CommunityPanel;',b'HubReporter;',b'/api/result',b'/api/participant',b'/api/account/create',b'/api/account/login',b'/api/account/password',b'/api/unlink',b'HubVault;',b'AccountFlow;',b'codz.hub.v2']:
            assert s in dex
    with tempfile.TemporaryDirectory() as tmp:
        broken=Path(tmp)/'modified.apk'
        data=bytearray(new.read_bytes())
        data[512]^=1
        broken.write_bytes(data)
        assert sp.run([*signer,broken],capture_output=True).returncode!=0
    print(variant,'package, code, ABI, signature continuity and tamper check passed',hashlib.sha256(new.read_bytes()).hexdigest())
