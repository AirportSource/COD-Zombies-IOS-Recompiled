"""Build the solo developer picker from the exact packaged item order."""
import json
import re


def catalogue(bank):
    rows = json.loads((bank / 'order.json').read_text(encoding='utf-8'))
    header = (bank / 'sights.h').read_text(encoding='utf-8')
    count = int(re.search(r'#define AR_COUNT (\d+)', header)[1])
    ids = re.findall(r'\{(0x[0-9a-f]{8}u),L"', header)[:count]
    by_slug = {row['slug']: (row, key) for row, key in zip(rows, ids, strict=True)}
    result = []
    for row in sorted(rows, key=lambda r: r['name'].casefold()):
        if row['kind'] != 'base':
            continue
        name = row['name']
        result.append(('BO - ' + name, by_slug[row['slug']][1]))
        if row.get('upgrade'):
            upgrade, key = by_slug[row['upgrade']]
            result.append(('PaP - ' + upgrade['name'] + ' (' + name + ')', key))
    if len(result) != count or len(set(ids)) != count or {k for _, k in result} != set(ids):
        raise ValueError('Developer catalogue does not cover each item exactly once')
    return result


def native(items, enabled):
    hashes = ',\n    '.join(k + ' /* ' + name + ' */' for name, k in items)
    return '''
static unsigned solo_bo_item(unsigned index){
    static const unsigned items[]={
    ''' + hashes + '''
    };
    if(!(''' + enabled + ''')||index>=sizeof(items)/sizeof(items[0]))return 0;
    return items[index];
}
#define SOLO_BO_ITEM solo_bo_item
#include "gameplay.h"
#undef SOLO_BO_ITEM'''


def replace(text, old, new):
    if text.count(old) != 1:
        raise ValueError('Developer picker hook changed: ' + old)
    return text.replace(old, new)


def windows(text, bank):
    items = catalogue(bank)
    enabled = 'custom_started&&custom_map&&!ar_online&&!room.active&&!network_match'
    text = replace(text, '#include "gameplay.h"', native(items, enabled))
    labels = ',\n        '.join('L' + json.dumps(name) for name, _ in items)
    start = text.index('    static const wchar_t *names[]={L"Give Weapon  -"')
    end = text.index('    for(int id=DEV_GOD;', start)
    text = text[:start] + text[end:]
    text = replace(text, '    choice(L"",DEV_ITEM,324,446,168,42);', '''
    static const wchar_t *names[]={L"Give Weapon",L"Ray Gun",L"Thompson",L"MP40",
        ''' + labels + '''
    };
    HWND picker=control(L"COMBOBOX",L"",DEV_ITEM,324,449,168,340,
        CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|CBS_DROPDOWNLIST|WS_VSCROLL);
    SendMessageW(picker,CB_SETDROPPEDWIDTH,390,0);
    int count=(''' + enabled + ''')?(int)(sizeof(names)/sizeof(names[0])):4;
    for(int i=0;i<count;i++)SendMessageW(picker,CB_ADDSTRING,0,(LPARAM)names[i]);
    SendMessageW(picker,CB_SETCURSEL,0,0);''')
    text = replace(text, '            if(id==DEV_ITEM)panel.flags=(panel.flags+4)&15;\n', '')
    # Share the dark theme and keyboard navigation with the map selector.
    selector = 'wp==AR_PREV||wp==AR_COUNT_BTN'
    if text.count(selector) != 2:
        raise ValueError('Missing combo box measure or draw handler')
    text = text.replace(selector, 'wp==DEV_ITEM||' + selector)
    text = replace(text, 'if(panel.tools&&solo_unlocked&&id>=DEV_GOD&&id<=DEV_ITEM&&HIWORD(wp)==BN_CLICKED){', '''
        if(panel.tools&&solo_unlocked&&id==DEV_ITEM&&HIWORD(wp)==CBN_SELCHANGE){
            int selected=(int)SendDlgItemMessageW(window,DEV_ITEM,CB_GETCURSEL,0,0);
            if(selected>=0)panel.flags=(panel.flags&3)|(selected<<2);
            return 0;
        }
        if(panel.tools&&solo_unlocked&&id>=DEV_GOD&&id<=DEV_POINTS&&HIWORD(wp)==BN_CLICKED){''')
    return replace(text, 'if(focusId==AR_PREV||focusId==AR_COUNT_BTN){',
                   'if(focusId==DEV_ITEM||focusId==AR_PREV||focusId==AR_COUNT_BTN){')


def mobile(root, bank):
    items = catalogue(bank)
    for path in ('arm32/native/coop.c', 'arm64/coop64.c'):
        f = root / path
        text = f.read_text(encoding='utf-8')
        text = replace(text, '#include "gameplay.h"', native(items, 'challenge_mode==1&&challenge_loaded==7'))
        text = replace(text, 'players==1945&&map>0&&map<=15',
                       f'players==1945&&map>0&&(map<=15||(challenge_mode==1&&map<{(4+len(items))*4}))')
        f.write_text(text, encoding='utf-8')
    f = root / 'java/NativeGameActivity.java'
    stock = 'new String[]{"No change","Ray Gun","Thompson","MP40"}'
    options = stock[:-1] + ',' + ','.join(json.dumps(name) for name, _ in items) + '}'
    text = replace(f.read_text(encoding='utf-8'), stock, 'challenge==1?' + options + ':' + stock)
    f.write_text(text, encoding='utf-8')
