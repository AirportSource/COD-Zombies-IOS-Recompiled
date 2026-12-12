"""Direct PC -> Oppo UDP and a temporary ADB loopback tunnel.
Run explicitly with the user's CPH2145 on the same private LAN. No VPN changes."""
import os, ipaddress, re, secrets, socket, subprocess, tempfile, threading
from pathlib import Path
w=Path(__file__).resolve().parent
root=w.parents[1]
adb=Path(os.environ.get('ADB', 'adb.exe'))
ndk=Path(os.environ['ANDROID_NDK_HOME'])/'toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe'
clang=Path('C:/Program Files/LLVM/bin/clang.exe')
def device(*args):
    return subprocess.check_output([adb,'-d',*args],timeout=12,text=True).strip()
def recv_all(sock,n):
    data=b''
    while len(data)<n:
        chunk=sock.recv(n-len(data))
        if not chunk: raise IOError('short tunnel reply')
        data+=chunk
    return data
def tunnel(udp,port):
    with socket.create_connection(('127.0.0.1',port),timeout=4) as tcp:
        tcp.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        for _ in range(25):
            msg,addr=udp.recvfrom(100)
            if len(msg)!=63: raise ValueError('bad UDP length')
            tcp.sendall(msg)
            udp.sendto(recv_all(tcp,19),addr)
def trial(mode,exe):
    usb=mode=='usb'
    local,other=('127.0.0.1',)*2 if usb else (phone,pc)
    token=str(1+secrets.randbelow(2**32-1))
    proc=subprocess.Popen([adb,'-d','shell','-T',remote,local,other,token,mode],
        stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    forward=None
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as proxy:
        try:
            greeting=proc.stdout.readline().strip()
            if not greeting.isdecimal(): raise ValueError('Android test failed: '+greeting)
            port=int(greeting)
            if usb:
                forward=int(device('forward','tcp:0',f'tcp:{port}'))
                proxy.bind(('127.0.0.1',0))
                proxy.settimeout(4)
                port=proxy.getsockname()[1]
                thread=threading.Thread(target=tunnel,args=(proxy,forward),daemon=True)
                thread.start()
            r=subprocess.run([exe,local,str(port),token],capture_output=True,timeout=16,text=True)
            print(r.stdout,end='',flush=True)
            if r.returncode:raise RuntimeError(r.stderr)
            if usb:thread.join(4)
            if proc.wait(timeout=4):raise RuntimeError('Android responder error '+str(proc.returncode))
        finally:
            if forward:device('forward','--remove',f'tcp:{forward}')
            if proc.poll() is None:proc.terminate()
            proc.wait(timeout=4)
assert device('shell','getprop','ro.product.model')=='CPH2145'
ip=ipaddress.ip_interface(re.search(r'\binet (\d+\.\d+\.\d+\.\d+/\d+)',device('shell','ip','-o','-4','addr','show','wlan0')).group(1))
assert ip.ip.is_private and not ip.ip.is_loopback and ip.network.prefixlen>=16
phone=str(ip.ip)
with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as route:
    route.connect((phone,30000))
    pc=route.getsockname()[0]
assert ipaddress.ip_address(pc) in ip.network and pc!=phone
remote='/data/local/tmp/codz_rtt_'+secrets.token_hex(10)
with tempfile.TemporaryDirectory(dir=w) as temp:
    exe=Path(temp)/'test-meter.exe'
    helper=Path(temp)/'test-reply'
    subprocess.run([clang,'-std=c17','-fms-extensions','-D_CRT_SECURE_NO_WARNINGS',
        '-O2','-Wall','-Wextra','-Werror','-I',root/'src/windows',w/'test_meter.c','-o',exe],check=True,cwd=temp)
    subprocess.run([ndk,'--target=aarch64-linux-android26','-O2','-Wall','-Wextra','-Werror',
        w/'test_reply.c','-o',helper],check=True,cwd=temp)
    device('push',str(helper),remote)
    try:
        device('shell','chmod','700',remote)
        for path in ('usb','udp'):
            print('PC -> Oppo CPH2145',path,flush=True)
            trial(path,exe)
    finally:
        assert re.fullmatch('/data/local/tmp/codz_rtt_[a-f0-9]{20}',remote)
        device('shell','rm','-f',remote)
        device('shell','test','!','-e',remote)
        print('Temporary Android responder removed.')
