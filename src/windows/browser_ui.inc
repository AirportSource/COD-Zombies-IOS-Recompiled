/* Cache a stable copy of exactly what the player saw in the list. */
static LobbyCard displayed[B_CAP];
static int shown;
static HWND rchild(int id){return GetDlgItem(lobby.window,id);}
static int picked_card(void){
    int i=(int)SendMessageW(rchild(RS_LIST),LB_GETCURSEL,0,0);
    return i>=0&&i<shown?i:-1;
}
static void browser_selection(void){
    int i=picked_card(),online=i>=0&&displayed[i].kind==B_WEB;
    EnableWindow(rchild(RS_CONNECT),i>=0);
    ShowWindow(rchild(RS_NAME),online?SW_HIDE:SW_SHOW);
    InvalidateRect(rchild(RS_CONNECT),NULL,FALSE);
    InvalidateRect(lobby.window,NULL,FALSE);
}
static void browser_update(void){
    if(!directory.dirty)return;
    directory.dirty=0;
    HWND list=rchild(RS_LIST);
    int current=picked_card(),pick=shown?-1:0;
    int top=(int)SendMessageW(list,LB_GETTOPINDEX,0,0);
    if(current>=0)for(int i=0;i<directory.n;i++)
        if(same_card(&displayed[current],directory.rows+i)){pick=i;break;}
    SendMessageW(list,WM_SETREDRAW,FALSE,0);
    SendMessageW(list,LB_RESETCONTENT,0,0);
    shown=0;
    for(int i=0;i<directory.n;i++){
        displayed[i]=directory.rows[i];
        if(SendMessageW(list,LB_ADDSTRING,0,(LPARAM)displayed[i].host)<0)break;
        shown++;
    }
    if(pick>=0&&pick<shown)SendMessageW(list,LB_SETCURSEL,pick,0);
    if(top>0&&top<shown)SendMessageW(list,LB_SETTOPINDEX,top,0);
    SendMessageW(list,WM_SETREDRAW,TRUE,0);
    ShowWindow(list,shown?SW_SHOW:SW_HIDE);
    InvalidateRect(list,NULL,TRUE);
    browser_selection();
}
static void browser_row(DRAWITEMSTRUCT *draw){
    if(draw->itemID>=(UINT)shown)return;
    const LobbyCard *c=displayed+draw->itemID;
    HDC dc=draw->hDC;
    int y=draw->rcItem.top,w=draw->rcItem.right,active=draw->itemState&ODS_SELECTED;
    rectfill(dc,0,y,w,46,INK);
    rectfill(dc,0,y,w,45,active?RGB(68,45,44):TILE);
    if(active)rectfill(dc,0,y,4,45,RED);
    label(dc,1,LITE,13,y+1,174,25,DT_LEFT|DT_END_ELLIPSIS,c->host);
    label(dc,0,active?ORANGE:ASH,13,y+23,174,20,DT_LEFT,L"Local Network");
    label(dc,1,LITE,192,y,183,45,DT_LEFT|DT_END_ELLIPSIS,room_levels[c->map]);
    wchar_t size[16];swprintf(size,16,L"%u / %u",c->count,c->limit);
    label(dc,1,RGB(154,224,182),w-68,y,52,45,DT_RIGHT,size);
    if(draw->itemState&ODS_FOCUS)DrawFocusRect(dc,&draw->rcItem);
}
static void browser_paint(HDC dc){
    label(dc,0,directory.lan_failed?ORANGE:ASH,28,80,170,24,DT_LEFT,
          directory.lan_failed?L"LAN unavailable":L"Local Network");
    label(dc,0,ASH,40,107,148,23,DT_LEFT,L"HOST  /  NETWORK");
    label(dc,0,ASH,221,107,140,23,DT_LEFT,L"MAP");
    label(dc,0,ASH,393,107,84,23,DT_RIGHT,L"PLAYERS");
    if(!shown){
        rectfill(dc,28,137,464,232,TILE);
        label(dc,1,LITE,34,205,452,34,DT_CENTER,L"No open rooms");
        label(dc,0,ASH,34,244,452,23,DT_CENTER,L"Hosts must list their rooms to appear here.");
        label(dc,0,ASH,34,266,452,23,DT_CENTER,L"The list refreshes automatically.");
    }
    {
        label(dc,1,LITE,28,383,130,30,DT_LEFT,L"Your Name");
        label(dc,0,lobby.error[0]?ORANGE:ASH,28,420,464,25,DT_LEFT|DT_END_ELLIPSIS,
              lobby.error[0]?lobby.error:
              L"Only public rooms with an open slot appear here.");
    }
}
