#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <algorithm>
using std::wstring;
struct Row { wstring name, purpose, state, source; };
std::vector<Row> rows;
HWND mainWin, heading, searchBox, refreshBtn, advancedBtn, list, footer;
HFONT font;
HANDLE advancedProcess, waitHandle;
const UINT ADV_CLOSED=WM_APP+1;
const wchar_t* base=L"Software\\Microsoft\\Windows\\CurrentVersion\\";
bool contains(const wstring& text,const wstring& query){
    return query.empty() || FindNLSStringEx(LOCALE_NAME_USER_DEFAULT,FIND_FROMSTART|NORM_IGNORECASE,
        text.c_str(),-1,query.c_str(),-1,nullptr,nullptr,nullptr,0)!=-1;
}
wstring describe(const wstring& n,const wstring& cmd){
    const struct {const wchar_t* stem; const wchar_t* purpose;} known[]={
        {L"OneDrive",L"同步云端文件"},{L"Steam",L"启动游戏客户端"},{L"SecurityHealth",L"显示 Windows 安全通知"},
        {L"ms-teams",L"接收团队消息"}};
    for(auto& k:known) if(contains(n,k.stem)||contains(cmd,k.stem))return wstring(k.purpose)+L"（按名称推测）";
    return L"登录后运行，用途待确认";
}
wstring status(HKEY hive,const wchar_t* bucket,const wstring& name,bool disabled){
    if(disabled)return L"已停用";
    if(!bucket)return L"已配置";
    wstring path=wstring(base)+L"Explorer\\StartupApproved\\"+bucket;
    BYTE data[64]={};DWORD size=sizeof(data),type=0;
    LONG r=RegGetValueW(hive,path.c_str(),name.c_str(),RRF_RT_REG_BINARY|RRF_SUBKEY_WOW6464KEY,&type,data,&size);
    if(r==ERROR_FILE_NOT_FOUND||r==ERROR_PATH_NOT_FOUND)return L"已配置";
    if(r!=ERROR_SUCCESS||!size)return L"状态待确认";
    if(data[0]==3||data[0]==7)return L"已停用";
    if(data[0]==2||data[0]==6)return L"已启用";
    return L"状态待确认";
}
int skipped;
void readKey(HKEY hive,const wchar_t* sub,REGSAM view,const wchar_t* bucket,bool off,const wstring& label){
    wstring path=wstring(sub)+(off?L"\\AutorunsDisabled":L""); HKEY key;
    LONG rc=RegOpenKeyExW(hive,path.c_str(),0,KEY_QUERY_VALUE|view,&key);
    if(rc!=ERROR_SUCCESS){if(rc!=ERROR_FILE_NOT_FOUND && rc!=ERROR_PATH_NOT_FOUND)++skipped;return;}
    DWORD maxName=0,maxData=0;
    if(RegQueryInfoKeyW(key,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,&maxName,&maxData,nullptr,nullptr)!=ERROR_SUCCESS){++skipped;RegCloseKey(key);return;}
    std::vector<wchar_t> name(maxName+2),data(maxData/2+2);
    for(DWORD i=0;;++i){
        DWORD n=(DWORD)name.size(),bytes=(DWORD)((data.size()-1)*2),type;
        rc=RegEnumValueW(key,i,name.data(),&n,nullptr,&type,(BYTE*)data.data(),&bytes);
        if(rc==ERROR_NO_MORE_ITEMS)break;
        if(rc!=ERROR_SUCCESS){++skipped;break;}
        if((type!=REG_SZ && type!=REG_EXPAND_SZ)||bytes<2)continue;
        data[bytes/2]=0;if(!data[0])continue;
        wstring nm(name.data(),n);
        rows.push_back({nm.empty()?L"（默认值）":nm,describe(nm,data.data()),status(hive,bucket,nm,off),label});
    }
    RegCloseKey(key);
}
void folder(const KNOWNFOLDERID& id,HKEY hive,const wchar_t* label,bool off){
    PWSTR loc=nullptr;if(FAILED(SHGetKnownFolderPath(id,KF_FLAG_DONT_VERIFY,nullptr,&loc))){++skipped;return;}
    wstring dir(loc);CoTaskMemFree(loc);
    WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW((dir+(off?L"\\AutorunsDisabled\\*":L"\\*")).c_str(),&fd);
    if(h==INVALID_HANDLE_VALUE){DWORD e=GetLastError();if(e!=ERROR_PATH_NOT_FOUND && e!=ERROR_FILE_NOT_FOUND)++skipped;return;}
    do{if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&_wcsicmp(fd.cFileName,L"desktop.ini")){
        wstring nm(fd.cFileName);rows.push_back({nm,describe(nm,L""),status(hive,L"StartupFolder",nm,off),label});
    }}while(FindNextFileW(h,&fd));
    if(GetLastError()!=ERROR_NO_MORE_FILES)++skipped;
    FindClose(h);
}
void filter(){
    wchar_t q[256]={};GetWindowTextW(searchBox,q,256);SendMessageW(list,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(list);
    int n=0;
    for(auto& r:rows){if(!contains(r.name,q)&&!contains(r.purpose,q)&&!contains(r.source,q))continue;
        LVITEMW it={};it.mask=LVIF_TEXT;it.iItem=n;it.pszText=r.name.data();ListView_InsertItem(list,&it);
        ListView_SetItemText(list,n,1,r.state.data());ListView_SetItemText(list,n,2,r.purpose.data());ListView_SetItemText(list,n,3,r.source.data());++n;}
    SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,TRUE);
    wstring message=L"显示 "+std::to_wstring(n)+L" / "+std::to_wstring(rows.size())+L" 项。已配置表示找到了启动入口。";
    if(skipped)message+=L" 部分位置读取受限。";SetWindowTextW(footer,message.c_str());
}
void refresh(){
    skipped=0;rows.clear();
    for(HKEY hive:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
        bool user=hive==HKEY_CURRENT_USER;wstring who=user?L"当前用户":L"所有用户";
        for(REGSAM view:{KEY_WOW64_64KEY,KEY_WOW64_32KEY}){
            if(user && view==KEY_WOW64_32KEY)continue;
            for(bool once:{false,true}){
                wstring sub=wstring(base)+(once?L"RunOnce":L"Run");
                wstring label=who+(once?L" · 下次登录":L" · 登录")+(view==KEY_WOW64_32KEY?L"（32 位）":L"");
                for(bool off:{false,true})readKey(hive,sub.c_str(),view,once?nullptr:(view==KEY_WOW64_32KEY?L"Run32":L"Run"),off,label);
            }
        }
        for(bool off:{false,true})folder(user?FOLDERID_Startup:FOLDERID_CommonStartup,hive,user?L"个人启动文件夹":L"公共启动文件夹",off);
    }
    std::stable_sort(rows.begin(),rows.end(),[](auto& a,auto& b){return _wcsicmp(a.name.c_str(),b.name.c_str())<0;});filter();
}
void CALLBACK finished(PVOID context,BOOLEAN){PostMessageW((HWND)context,ADV_CLOSED,0,0);}
void openAdvanced(){
    if(advancedProcess)return;
    wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n||n==32768)return;wstring dir(path,n);dir.resize(dir.find_last_of(L'\\'));
    wstring exe=dir+L"\\进阶工具.exe", cmd=L"\""+exe+L"\"";
    STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi={};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,dir.c_str(),&si,&pi)){
        MessageBoxW(mainWin,L"此公开版本只提供登录项查看。如已合法取得配套工具，请将进阶工具.exe 放在同一目录。",L"无法打开进阶工具",MB_OK);return;}
    CloseHandle(pi.hThread);advancedProcess=pi.hProcess;
    if(!RegisterWaitForSingleObject(&waitHandle,advancedProcess,finished,mainWin,INFINITE,WT_EXECUTEONLYONCE)){
        CloseHandle(advancedProcess);advancedProcess=nullptr;return;}
    EnableWindow(advancedBtn,FALSE);SetWindowTextW(advancedBtn,L"进阶工具已打开");
}
HWND control(HWND w,const wchar_t* cls,const wchar_t* text,DWORD style,int id){
    HWND c=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,0,0,1,1,w,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);return c;
}
static HWND aboutWindow;
static LRESULT CALLBACK aboutProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
    case WM_CREATE:{
        HWND mark=control(w,L"BUTTON",L"启动清单图标",BS_ICON|WS_TABSTOP,11);
        HICON icon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,48,48,LR_SHARED);
        SendMessageW(mark,BM_SETIMAGE,IMAGE_ICON,(LPARAM)icon);
        MoveWindow(mark,18,18,64,64,TRUE);
        HWND title=control(w,L"STATIC",L"启动项管家\n署名：九术一华",0,12);
        MoveWindow(title,98,26,245,55,TRUE);
        HWND note=control(w,L"STATIC",L"轻量首页 · 进阶工具按需打开",0,13);
        MoveWindow(note,18,100,326,56,TRUE);
        HWND close=control(w,L"BUTTON",L"关闭",WS_TABSTOP|BS_DEFPUSHBUTTON,IDOK);
        MoveWindow(close,248,160,88,30,TRUE);return 0;}
    case WM_COMMAND:
        if(LOWORD(a)==11 && HIWORD(a)==BN_CLICKED){
            LONG_PTR taps=GetWindowLongPtrW(w,GWLP_USERDATA)+1;
            SetWindowLongPtrW(w,GWLP_USERDATA,taps);
            if(taps==5)SetDlgItemTextW(w,13,L"✓ 清单留白成功。\n开机的路，给重要的事留着。——九术一华");
            return 0;
        }
        if(LOWORD(a)==IDOK || LOWORD(a)==IDCANCEL){DestroyWindow(w);return 0;}break;
    case WM_DESTROY:aboutWindow=nullptr;return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
static void showAbout(HWND parent){
    if(aboutWindow){SetForegroundWindow(aboutWindow);return;}
    RECT pos;GetWindowRect(parent,&pos);
    aboutWindow=CreateWindowExW(WS_EX_DLGMODALFRAME,L"StartupDailyAbout",L"关于启动项管家",
        WS_CAPTION|WS_SYSMENU|WS_VISIBLE,pos.left+40,pos.top+40,370,240,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
}

LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
    case WM_CREATE:{
        mainWin=w;font=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
        heading=control(w,L"STATIC",L"登录后，哪些应用会自己打开？先核对名称和用途，不确定就保留原状。",0,0);
        searchBox=control(w,L"EDIT",L"",WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,1);
        SendMessageW(searchBox,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索名称、用途或位置");SendMessageW(searchBox,EM_SETLIMITTEXT,255,0);
        refreshBtn=control(w,L"BUTTON",L"刷新",WS_TABSTOP,2);advancedBtn=control(w,L"BUTTON",L"进阶工具",WS_TABSTOP,3);
        control(w,L"BUTTON",L"关于",WS_TABSTOP,5);
        list=control(w,WC_LISTVIEWW,L"",WS_TABSTOP|LVS_REPORT|LVS_SINGLESEL|WS_BORDER,4);
        ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
        const wchar_t* heads[]={L"应用名称",L"状态",L"用途线索",L"启动位置"};int widths[]={240,100,290,170};
        for(int i=0;i<4;i++){LVCOLUMNW c={};c.mask=LVCF_TEXT|LVCF_WIDTH;c.cx=widths[i];c.pszText=(LPWSTR)heads[i];ListView_InsertColumn(list,i,&c);}
        footer=control(w,L"STATIC",L"",0,0);refresh();return 0;}
    case WM_SIZE:{
        int x=LOWORD(b),y=HIWORD(b);if(!footer)return 0;
        MoveWindow(heading,16,12,x-32,28,TRUE);MoveWindow(searchBox,16,47,x-310,32,TRUE);
        MoveWindow(refreshBtn,x-283,47,72,32,TRUE);MoveWindow(advancedBtn,x-203,47,119,32,TRUE);
        MoveWindow(GetDlgItem(w,5),x-78,47,62,32,TRUE);
        MoveWindow(list,16,91,x-32,y-136,TRUE);MoveWindow(footer,16,y-35,x-32,28,TRUE);return 0;}
    case WM_GETMINMAXINFO:((MINMAXINFO*)b)->ptMinTrackSize={650,290};return 0;
    case WM_COMMAND:
        if(LOWORD(a)==1 && HIWORD(a)==EN_CHANGE && footer)filter();
        if(LOWORD(a)==2)refresh();
        if(LOWORD(a)==3)openAdvanced();
        if(LOWORD(a)==5)showAbout(w);return 0;
    case ADV_CLOSED:
        if(waitHandle)UnregisterWaitEx(waitHandle,INVALID_HANDLE_VALUE);waitHandle=nullptr;
        if(advancedProcess)CloseHandle(advancedProcess);advancedProcess=nullptr;
        EnableWindow(advancedBtn,TRUE);SetWindowTextW(advancedBtn,L"进阶工具");refresh();return 0;
    case WM_DESTROY:
        if(waitHandle)UnregisterWaitEx(waitHandle,INVALID_HANDLE_VALUE);
        if(advancedProcess)CloseHandle(advancedProcess);
        DeleteObject(font);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int show){
    SetProcessDPIAware();CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&ic);
    WNDCLASSEXW wc={sizeof(wc)};wc.hInstance=h;wc.lpfnWndProc=proc;wc.lpszClassName=L"StartupDailyLite";wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=(HICON)LoadImageW(h,MAKEINTRESOURCEW(101),IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_SHARED);
    wc.hIconSm=(HICON)LoadImageW(h,MAKEINTRESOURCEW(101),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
    RegisterClassExW(&wc);
    WNDCLASSEXW aboutClass=wc;aboutClass.lpfnWndProc=aboutProc;aboutClass.lpszClassName=L"StartupDailyAbout";RegisterClassExW(&aboutClass);
    HWND w=CreateWindowW(wc.lpszClassName,L"启动项管家 · 轻量版",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,900,540,nullptr,nullptr,h,nullptr);
    if(!w)return 1;ShowWindow(w,show);SetFocus(searchBox);MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0){
        if(aboutWindow && (m.hwnd==aboutWindow || IsChild(aboutWindow,m.hwnd))){
            if(m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE){DestroyWindow(aboutWindow);continue;}
            if(IsDialogMessageW(aboutWindow,&m))continue;
        }
        if(m.message==WM_KEYDOWN && m.wParam==VK_F5){refresh();continue;}
        if(!IsDialogMessageW(w,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
    }CoUninitialize();return 0;
}