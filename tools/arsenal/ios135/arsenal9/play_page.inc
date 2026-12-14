static void map_page(HDC dc){
    rectfill(dc,28,74,464,1,RGB(81,78,73));
    label(dc,0,ORANGE,28,86,245,24,DT_LEFT,L"ARSENAL   /   09");
    label(dc,0,ASH,252,86,240,24,DT_RIGHT,L"ONE WINDOW   /   WINDOWS");
    label(dc,1,LITE,28,119,464,27,DT_LEFT,L"Online co-op");
    label(dc,0,ASH,28,151,464,24,DT_LEFT,L"Use your regular Online profile. Everyone needs Arsenal 9.");
    label(dc,0,LITE,28,235,212,35,DT_LEFT,L"Auto-start at");
    rectfill(dc,28,284,464,1,TILE);
    label(dc,1,LITE,28,297,464,27,DT_LEFT,L"Local network");
    label(dc,0,ASH,28,327,464,23,DT_LEFT,L"Play on the same network without an account.");
    label(dc,0,LITE,28,360,118,34,DT_LEFT,L"LAN name");
    label(dc,0,ASH,28,479,464,24,DT_LEFT,L"Online rooms are public. LAN rooms stay on your network.");
    label(dc,0,ASH,28,507,464,24,DT_LEFT,L"Custom matches do not update your Community Hub stats.");
    rectfill(dc,28,panel.height-82,464,1,TILE);
}
static void ar_name(HWND owner,wchar_t alias[21]){
    wchar_t raw[32]={0};int n=0;
    GetDlgItemTextW(owner,AR_NAME,raw,32);
    for(int i=0;raw[i]&&n<13;i++){
        wchar_t ch=raw[i];
        if((ch>=L'a'&&ch<=L'z')||(ch>=L'A'&&ch<=L'Z')||
                (ch>=L'0'&&ch<=L'9')||ch==L'_'||ch==L'-')alias[n++]=ch;
    }
    alias[n]=0;
    if(!n)lstrcpyW(alias,L"Player");
    SetDlgItemTextW(owner,AR_NAME,alias);
    if(*ini)WritePrivateProfileStringW(L"Rooms",L"Alias",alias,ini);
}
