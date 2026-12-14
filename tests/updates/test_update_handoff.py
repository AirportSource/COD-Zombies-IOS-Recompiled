"""Check that the game's launcher closes once the setup EXE starts an update.
Usage: python test_update_handoff.py <windows-build>
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

setup = Path(__file__).resolve().parents[2]/'packaging/windows'

cases = r'''
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
static struct {int type,done;} panel;
static DWORD exit_code; static int killed, closed;
#define GetExitCodeProcess(h, c) (*(c) = exit_code, TRUE)
#define CloseHandle(h) (closed++, TRUE)
#define KillTimer(w, id) (killed = (id), TRUE)
SERVICE
int main(void){
    HWND win = (HWND)1;
    /* Still running: keep waiting. */
    service_process = (HANDLE)1; exit_code = STILL_ACTIVE;
    service_poll(win); assert(service_process && !panel.done && !closed);
    /* Closed without an update: the launcher stays. */
    exit_code = 0; service_poll(win);
    assert(!service_process && !panel.done && closed == 1 && killed == 746);
    /* An update started from the launcher: it closes. */
    service_process = (HANDLE)1; exit_code = 10; service_poll(win);
    assert(panel.done == -1 && closed == 2);
    /* Never close an in-game settings panel. */
    panel = (typeof(panel)){1, 0}; service_process = (HANDLE)1; service_poll(win);
    assert(!panel.done);
    /* Nothing to watch. */
    panel.type = 0; service_poll(win); assert(!panel.done);
    return 0;
}
'''

def test(windows):
    host = (windows/'host.c').read_text(encoding='utf8')
    assert 'case WM_TIMER:if(wp==745)profile_poll(window);if(wp==746)service_poll(window);return 0;' in host
    assert 'service_process=proc.hProcess;SetTimer(window,746,250,NULL);' in host
    start = host.index('static HANDLE service_process;')
    service = host[start:host.index('\n}', host.index('static void service_poll', start))+2]
    community = (setup/'Community.cs').read_text(encoding='utf8')
    main = (setup/'Setup.cs').read_text(encoding='utf8')
    assert re.search(r'const int UpdateStartedExit=10;', community)
    assert 'if(OfferUpdate(true)){UpdateStarted=true;f.Close();}' in community
    assert community.count('if(UpdateStarted&&!owner.IsDisposed)owner.Close();') == 2
    for route in ('UpdateDialog(null);return UpdateStarted?UpdateStartedExit:0;',
                  'Board(null);return UpdateStarted?UpdateStartedExit:0;'):
        assert route in main, route
    assert 'if(code==10&&!panel.type)panel.done=-1;' in service
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp)/'handoff.c'
        src.write_text(cases.replace('SERVICE', service), encoding='utf8')
        exe = src.with_suffix('.exe')
        subprocess.run([os.environ.get('CC', 'clang'), '-std=gnu17', '-Wno-macro-redefined', str(src), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
    print('PASS the launcher closes after Updates or Community Hub starts an update, and only then')

if __name__ == '__main__':
    test(Path(sys.argv[1]))
