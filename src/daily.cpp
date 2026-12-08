#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <algorithm>
#include <wintrust.h>
#include <softpub.h>
#pragma comment(lib,"wintrust.lib")
#pragma comment(lib,"crypt32.lib")
using std::wstring;
struct Row { wstring name, purpose, state, source, target, personal; HICON icon=nullptr; bool tried=false; wstring backup,iconExe,iconLink,menuIcon; int menuIndex=0; };
std::vector<Row> rows;
HWND mainWin, heading, searchBox, refreshBtn, advancedBtn, list, footer;
HFONT font,titleFont;
HWND guide;
HBRUSH paper;
int dpi=96;
int px(int x){return MulDiv(x,dpi,96);}

HANDLE advancedProcess, waitHandle;
const UINT ADV_CLOSED=WM_APP+1;
const wchar_t* base=L"Software\\Microsoft\\Windows\\CurrentVersion\\";
bool contains(const wstring& text,const wstring& query){
    return query.empty() || FindNLSStringEx(LOCALE_NAME_USER_DEFAULT,FIND_FROMSTART|NORM_IGNORECASE,
        text.c_str(),-1,query.c_str(),-1,nullptr,nullptr,nullptr,0)!=-1;
}
bool localFile(const wstring& p,bool directory=false){
    if(p.size()<4 || !iswalpha(p[0]) || p.substr(1,2)!=L":\\" || p.find_first_of(L"/%",3)!=wstring::npos || p.find(L':',2)!=wstring::npos)return false;
    if(GetDriveTypeW(p.substr(0,3).c_str())!=DRIVE_FIXED)return false;
    size_t start=3;
    while(start<p.size()){size_t end=p.find(L'\\',start);auto part=p.substr(start,end-start);
        if(part.empty() || part.back()==L'.' || part.back()==L' ')return false;
        DWORD at=GetFileAttributesW(p.substr(0,end).c_str());
        if(at==INVALID_FILE_ATTRIBUTES || (at&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))return false;
        if(end==wstring::npos)return bool(at&FILE_ATTRIBUTE_DIRECTORY)==directory;
        start=end+1;
    }return false;
}
wstring commandTarget(wstring c){wchar_t expanded[32768];auto len=ExpandEnvironmentStringsW(c.c_str(),expanded,32768);if(len&&len<=32768)c=expanded;int n=0;LPWSTR* args=CommandLineToArgvW(c.c_str(),&n);
    wstring p=args&&n?args[0]:L"";if(args)LocalFree(args);return p;}
wstring shortcutTarget(const wstring& p,wstring* icon=nullptr,int* index=nullptr,bool* bare=nullptr){
    if(!localFile(p))return L"";IShellLinkW* link=nullptr;wstring result;
    if(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))){
        IPersistFile* file=nullptr;if(SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))){
            wchar_t buf[MAX_PATH]={};if(SUCCEEDED(file->Load(p.c_str(),STGM_READ)) && SUCCEEDED(link->GetPath(buf,MAX_PATH,nullptr,SLGP_RAWPATH))){result=buf;
                if(icon && index && SUCCEEDED(link->GetIconLocation(buf,MAX_PATH,index)))*icon=buf;
                if(bare)*bare=SUCCEEDED(link->GetArguments(buf,MAX_PATH)) && !*buf;
            }
            file->Release();}link->Release();}return result;
}
wstring signedPublisher(const wstring& path){
    WINTRUST_FILE_INFO file={sizeof(file)};file.pcwszFilePath=path.c_str();
    WINTRUST_DATA data={sizeof(data)};data.dwUIChoice=WTD_UI_NONE;data.fdwRevocationChecks=WTD_REVOKE_NONE;
    data.dwUnionChoice=WTD_CHOICE_FILE;data.pFile=&file;data.dwStateAction=WTD_STATEACTION_VERIFY;
    data.dwProvFlags=WTD_CACHE_ONLY_URL_RETRIEVAL|WTD_REVOCATION_CHECK_NONE;
    GUID policy=WINTRUST_ACTION_GENERIC_VERIFY_V2;wstring result;
    if(WinVerifyTrust(nullptr,&policy,&data)==ERROR_SUCCESS){
        auto prov=WTHelperProvDataFromStateData(data.hWVTStateData);
        auto signer=prov?WTHelperGetProvSignerFromChain(prov,0,FALSE,0):nullptr;
        if(signer&&signer->csCertChain){wchar_t name[512]={};CertGetNameStringW(signer->pasCertChain[0].pCert,CERT_NAME_SIMPLE_DISPLAY_TYPE,0,nullptr,name,512);result=name;}
    }
    data.dwStateAction=WTD_STATEACTION_CLOSE;WinVerifyTrust(nullptr,&policy,&data);return result;
}
void identify(Row& row,wstring p){
    row.purpose=L"用途还无法确认";
    if(p.size()<5 || _wcsicmp(p.c_str()+p.size()-4,L".exe") || !localFile(p))return;
    row.iconExe=p;
    struct SignedApp{const wchar_t *exe,*publisher,*name,*purpose;};
    static const SignedApp apps[]={
        {L"OneDrive.exe",L"Microsoft Corporation",L"OneDrive",L"同步照片和文件"},
        {L"msedge.exe",L"Microsoft Corporation",L"Microsoft Edge",L"提前准备浏览器，方便打开网页"},
        {L"steam.exe",L"Valve Corp.",L"Steam",L"下载和启动你的游戏"},
        {L"YunDetectService.exe",L"Beijing Baidu Netcom Science Technology Co., Ltd.",L"百度网盘辅助程序",L"为网盘客户端提供辅助服务"},
        {L"updater.exe",L"Google LLC",L"Google 更新程序",L"检查 Google 软件更新"},
        {L"GeminiAppLauncher.exe",L"Google LLC",L"Gemini",L"打开 AI 助手，提问或写作"},
        {L"RtkAudUService64.exe",L"Realtek Semiconductor Corp.",L"Realtek 音频服务",L"支持电脑扬声器和耳机的声音功能"},
        {L"vmware-tray.exe",L"VMware, Inc.",L"VMware Workstation",L"在通知区域查看虚拟机"},
        {L"RvRvpnGui.exe",L"Famatech Corp.",L"Radmin VPN",L"连接虚拟局域网"},
        {L"SecurityHealthSystray.exe",L"Microsoft Windows",L"Windows 安全中心",L"查看电脑安全提醒"}
    };
    auto leaf=p.substr(p.find_last_of(L'\\')+1);
    for(auto& app:apps)if(!_wcsicmp(leaf.c_str(),app.exe)){
        if(!_wcsicmp(signedPublisher(p).c_str(),app.publisher)){row.target=p;row.name=app.name;row.purpose=app.purpose;return;}
        break;
    }
    // Read embedded resources only for executables within installed program directories.
    for(auto env:{L"ProgramFiles",L"ProgramFiles(x86)",L"SystemRoot"}){
        wchar_t buf[MAX_PATH];auto n=GetEnvironmentVariableW(env,buf,MAX_PATH);if(!n||n>=MAX_PATH)continue;
        wstring root=wstring(buf)+L"\\";if(_wcsnicmp(root.c_str(),p.c_str(),root.size()))continue;
        row.target=p;
        struct Known{const wchar_t* rel;const wchar_t* name;const wchar_t* use;};
        for(auto k:{Known{L"Steam\\steam.exe",L"Steam",L"下载和启动你的游戏"},Known{L"Microsoft OneDrive\\OneDrive.exe",L"OneDrive",L"同步照片和文件"},Known{L"System32\\SecurityHealthSystray.exe",L"Windows 安全中心",L"查看电脑安全提醒"}})
            if(!_wcsicmp(p.c_str()+root.size(),k.rel)){row.name=k.name;row.purpose=k.use;}
        break;
    }
}
wstring status(HKEY hive,const wchar_t* bucket,const wstring& name,bool disabled){
    if(disabled)return L"开机不打开";
    if(!bucket)return L"无法确认";
    wstring path=wstring(base)+L"Explorer\\StartupApproved\\"+bucket;
    BYTE data[64]={};DWORD size=sizeof(data),type=0;
    LONG r=RegGetValueW(hive,path.c_str(),name.c_str(),RRF_RT_REG_BINARY|RRF_SUBKEY_WOW6464KEY,&type,data,&size);
    if(r==ERROR_FILE_NOT_FOUND||r==ERROR_PATH_NOT_FOUND)return L"无法确认";
    if(r!=ERROR_SUCCESS||!size)return L"无法确认";
    if(data[0]==3||data[0]==7)return L"开机不打开";
    if(data[0]==2||data[0]==6)return L"开机打开";
    return L"无法确认";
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
        rows.push_back({nm.empty()?L"（默认值）":nm,L"",status(hive,bucket,nm,off),label});identify(rows.back(),commandTarget(data.data()));
    }
    RegCloseKey(key);
}
void folder(const KNOWNFOLDERID& id,HKEY hive,const wchar_t* label,bool off){
    PWSTR loc=nullptr;if(FAILED(SHGetKnownFolderPath(id,KF_FLAG_DONT_VERIFY,nullptr,&loc))){++skipped;return;}
    wstring dir(loc);CoTaskMemFree(loc);if(!localFile(dir,true)){++skipped;return;}if(off && !localFile(dir+L"\\AutorunsDisabled",true))return;
    WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW((dir+(off?L"\\AutorunsDisabled\\*":L"\\*")).c_str(),&fd);
    if(h==INVALID_HANDLE_VALUE){DWORD e=GetLastError();if(e!=ERROR_PATH_NOT_FOUND && e!=ERROR_FILE_NOT_FOUND)++skipped;return;}
    do{if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&_wcsicmp(fd.cFileName,L"desktop.ini")){
        wstring nm(fd.cFileName);rows.push_back({nm,L"用途还无法确认",status(hive,L"StartupFolder",nm,off),label});
        if(nm.size()>4 && !_wcsicmp(nm.c_str()+nm.size()-4,L".lnk")){
            auto& r=rows.back();r.name.resize(r.name.size()-4);if(!off && hive==HKEY_CURRENT_USER)r.personal=nm;
            identify(r,shortcutTarget(dir+(off?L"\\\\AutorunsDisabled\\\\":L"\\\\")+nm));r.iconLink=dir+(off?L"\\AutorunsDisabled\\":L"\\")+nm;
            auto raw=shortcutTarget(r.iconLink);if(localFile(raw))r.iconExe=raw;}
    }}while(FindNextFileW(h,&fd));
    if(GetLastError()!=ERROR_NO_MORE_FILES)++skipped;
    FindClose(h);
}
void filter(){
    wchar_t q[256]={};GetWindowTextW(searchBox,q,256);SendMessageW(list,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(list);
    int n=0;
    for(auto& r:rows){if(!contains(r.name,q)&&!contains(r.purpose,q))continue;
        LVITEMW it={};it.mask=LVIF_TEXT|LVIF_PARAM;it.lParam=&r-rows.data();it.iItem=n;it.pszText=r.name.data();ListView_InsertItem(list,&it);
        ListView_SetItemText(list,n,1,r.purpose.data());ListView_SetItemText(list,n,2,r.state.data());++n;}
    SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,TRUE);
    int on=0,off=0,mix=0;
    for(const auto& r:rows){on+=r.state==L"开机打开";off+=r.state==L"开机不打开";mix+=r.state==L"部分打开";}
    wstring message=L"自动打开 "+std::to_wstring(on)+L"    ·    不会打开 "+std::to_wstring(off)+L"    ·    待确认 "+std::to_wstring(rows.size()-on-off-mix);if(mix)message+=L"    ·    部分打开 "+std::to_wstring(mix);
    if(skipped)message+=L"    部分位置无法读取";
    SetWindowTextW(guide,message.c_str());
    SetWindowTextW(footer,n?L"点一下应用可查看来源或管理。已停止的个人快捷方式可在「更多工具」恢复。":L"没有找到应用。可以换个名称搜索。");
}
void backups(){
    PWSTR loc=nullptr;if(FAILED(SHGetKnownFolderPath(FOLDERID_Startup,KF_FLAG_DONT_VERIFY,nullptr,&loc)))return;
    wstring root(loc);CoTaskMemFree(loc);auto slash=root.rfind(L'\\');if(slash==wstring::npos)return;
    root=root.substr(0,slash)+L"\\StartupManager-LinkBackup";if(!localFile(root,true))return;
    WIN32_FIND_DATAW d;HANDLE h=FindFirstFileW((root+L"\\*").c_str(),&d);if(h==INVALID_HANDLE_VALUE)return;
    do{wstring hash=d.cFileName;if(hash.size()!=64 || hash.find_first_not_of(L"0123456789abcdefABCDEF")!=wstring::npos)continue;
        auto folder=root+L"\\"+hash;if(!localFile(folder,true))continue;
        WIN32_FIND_DATAW f;HANDLE j=FindFirstFileW((folder+L"\\*.lnk").c_str(),&f);if(j==INVALID_HANDLE_VALUE)continue;
        do{wstring name=f.cFileName,path=folder+L"\\"+name;if(!localFile(path))continue;
            Row r={name.substr(0,name.size()-4),L"用途还无法确认",L"开机不打开",L"个人快捷方式备份"};r.personal=name;r.backup=hash;
            r.iconLink=path;identify(r,shortcutTarget(path));rows.push_back(r);
        }while(FindNextFileW(j,&f));FindClose(j);
    }while(FindNextFileW(h,&d));FindClose(h);
}
void groupKnown(){
    std::vector<Row> result;
    for(auto& r:rows){
        auto match=std::find_if(result.begin(),result.end(),[&](const Row& a){
            return r.personal.empty()&&a.personal.empty()&&!r.target.empty()&&r.purpose!=L"用途还无法确认"&&!_wcsicmp(a.target.c_str(),r.target.c_str());});
        if(match==result.end()){result.push_back(r);continue;}
        if(match->source.find(L'\n')==wstring::npos)match->source+=L"（"+match->state+L"）";
        match->source+=L"\n"+r.source+L"（"+r.state+L"）";
        if(match->state!=r.state)match->state=L"部分打开";
    }rows.swap(result);
}
bool endsWith(const wstring& path,const wchar_t* ext){
    auto n=wcslen(ext);return path.size()>=n && !_wcsicmp(path.c_str()+path.size()-n,ext);
}
HICON resourceIcon(const wstring& path,int index){
    if(!(endsWith(path,L".ico")||endsWith(path,L".exe")||endsWith(path,L".dll")) || !localFile(path))return nullptr;
    HICON icon=nullptr;
    if(endsWith(path,L".ico"))icon=(HICON)LoadImageW(nullptr,path.c_str(),IMAGE_ICON,0,0,LR_LOADFROMFILE|LR_DEFAULTSIZE);
    else if(index!=-1)ExtractIconExW(path.c_str(),index,&icon,nullptr,1);
    return icon;
}
void matchMenu(const wstring& folder,int depth,unsigned& budget){
    if(!budget || !localFile(folder,true))return;
    WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((folder+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE)return;
    do{
        if(!budget)break;
        wstring name=f.cFileName;if(name==L"."||name==L".."||(f.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))continue;
        --budget;wstring path=folder+L"\\"+name;
        if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){if(depth<3)matchMenu(path,depth+1,budget);continue;}
        if(!endsWith(name,L".lnk"))continue;
        wstring icon;int index=0;bool bare=false;
        auto target=shortcutTarget(path,&icon,&index,&bare);
        if(!bare || !endsWith(target,L".exe") || icon.empty())continue;
        for(auto& r:rows){
            if(r.menuIcon.empty() && !r.iconExe.empty() && !_wcsicmp(target.c_str(),r.iconExe.c_str()) && localFile(icon)){
                r.menuIcon=icon;r.menuIndex=index;
            }
        }
    }while(FindNextFileW(h,&f));FindClose(h);
}
HICON applicationIcon(const Row& r){
    if(!r.iconLink.empty()){
        wstring icon;int index=0;auto current=shortcutTarget(r.iconLink,&icon,&index);
        if(!localFile(current) || _wcsicmp(current.c_str(),r.iconExe.c_str()))return nullptr;
        if(auto h=resourceIcon(icon,index))return h;
    }
    if(auto h=resourceIcon(r.menuIcon,r.menuIndex))return h;
    return resourceIcon(r.iconExe.empty()?r.target:r.iconExe,0);
}
void refresh(){
    for(auto& r:rows)if(r.icon)DestroyIcon(r.icon);skipped=0;rows.clear();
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
    backups();groupKnown();
    for(auto id:{FOLDERID_Programs,FOLDERID_CommonPrograms}){
        PWSTR path=nullptr;if(SUCCEEDED(SHGetKnownFolderPath(id,KF_FLAG_DONT_VERIFY,nullptr,&path))){
            unsigned budget=2000;matchMenu(path,0,budget);CoTaskMemFree(path);}
    }std::stable_sort(rows.begin(),rows.end(),[](auto& a,auto& b){if(a.target.empty()!=b.target.empty())return !a.target.empty();return _wcsicmp(a.name.c_str(),b.name.c_str())<0;});filter();
}
void CALLBACK finished(PVOID context,BOOLEAN){PostMessageW((HWND)context,ADV_CLOSED,0,0);}
void openAdvanced(wstring item=L"",wstring backup=L""){
    if(advancedProcess)return;
    wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n||n==32768)return;wstring dir(path,n);dir.resize(dir.find_last_of(L'\\'));
    wstring exe=dir+L"\\进阶工具.exe", cmd=L"\""+exe+L"\"";
    if(!item.empty() && item.find_first_of(L"\"\\/:*?<>|")==wstring::npos)cmd+=L" \""+item+L"\"";
    if(!item.empty())cmd+=L" "+(backup.empty()?wstring(L"active"):backup);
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
        mainWin=w;dpi=GetDpiForWindow(w);
        font=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
        titleFont=CreateFontW(-px(28),0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
        paper=CreateSolidBrush(RGB(246,250,248));
        heading=control(w,L"STATIC",L"开机应用",0,0);SendMessageW(heading,WM_SETFONT,(WPARAM)titleFont,TRUE);
        control(w,L"STATIC",L"找到熟悉的图标，看看哪些应用会在你登录后自己打开。",0,8);
        guide=control(w,L"STATIC",L"",0,9);
        control(w,L"STATIC",L"搜索应用",SS_CENTERIMAGE,10);searchBox=control(w,L"EDIT",L"",WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,1);
        SendMessageW(searchBox,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索应用名称或用途");SendMessageW(searchBox,EM_SETLIMITTEXT,255,0);
        refreshBtn=control(w,L"BUTTON",L"刷新",WS_TABSTOP,2);advancedBtn=control(w,L"BUTTON",L"更多工具",WS_TABSTOP,3);
        control(w,L"BUTTON",L"关于",WS_TABSTOP,5);
        list=control(w,WC_LISTVIEWW,L"",WS_TABSTOP|LVS_REPORT|LVS_SINGLESEL|LVS_NOCOLUMNHEADER|LVS_OWNERDRAWFIXED,4);
        ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_TRACKSELECT);
        ListView_SetHoverTime(list,2000);const wchar_t* heads[]={L"应用名称",L"它做什么",L"登录时"};int widths[]={250,290,200};
        HIMAGELIST heights=ImageList_Create(1,px(66),ILC_COLOR32,1,1);ListView_SetImageList(list,heights,LVSIL_SMALL);
        for(int i=0;i<1;i++){LVCOLUMNW c={};c.mask=LVCF_TEXT|LVCF_WIDTH;c.cx=widths[i];c.pszText=(LPWSTR)heads[i];ListView_InsertColumn(list,i,&c);}
        footer=control(w,L"STATIC",L"",0,0);refresh();return 0;}
    case WM_SIZE:{
        int x=LOWORD(b),y=HIWORD(b);if(!footer)return 0;
        int m=px(26),g=px(8),width=x-2*m;
        MoveWindow(heading,m,px(20),width,px(42),TRUE);MoveWindow(GetDlgItem(w,8),m,px(70),width,px(28),TRUE);
        MoveWindow(guide,m,px(108),width,px(26),TRUE);
        int right=x-m,top=px(150),ht=px(34);
        MoveWindow(GetDlgItem(w,5),right-px(64),top,px(64),ht,TRUE);right-=px(64)+g;
        MoveWindow(advancedBtn,right-px(120),top,px(120),ht,TRUE);right-=px(120)+g;
        MoveWindow(refreshBtn,right-px(70),top,px(70),ht,TRUE);right-=px(70)+g;
        MoveWindow(GetDlgItem(w,10),m,top,px(78),ht,TRUE);MoveWindow(searchBox,m+px(80),top,right-m-px(80),ht,TRUE);
        MoveWindow(list,m,px(200),width,y-px(254),TRUE);MoveWindow(footer,m,y-px(39),width,px(32),TRUE);
        int avail=width-px(36);ListView_SetColumnWidth(list,0,avail);ListView_SetColumnWidth(list,1,0);ListView_SetColumnWidth(list,2,0);return 0;}
    case WM_DRAWITEM:{
        auto d=(DRAWITEMSTRUCT*)b;if(d->CtlID!=4||d->itemID==(UINT)-1)return FALSE;
        auto& r=rows.at(d->itemData);auto dc=d->hDC;RECT box=d->rcItem, client={};GetClientRect(list,&client);box.left=0;box.right=client.right;
        bool sel=d->itemState&ODS_SELECTED; bool hot=(int)d->itemID==ListView_GetHotItem(list);
        int save=SaveDC(dc);SetDCBrushColor(dc,sel?RGB(224,242,237):(hot?RGB(240,248,245):RGB(255,255,255)));FillRect(dc,&box,(HBRUSH)GetStockObject(DC_BRUSH));
        int x=box.left+px(16),y=(box.top+box.bottom-px(36))/2;
        if(!r.tried){r.tried=true;r.icon=applicationIcon(r);}
        if(r.icon)DrawIconEx(dc,x,y,r.icon,px(36),px(36),0,nullptr,DI_NORMAL);
        else{SelectObject(dc,GetStockObject(NULL_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));SetDCBrushColor(dc,RGB(226,236,235));RoundRect(dc,x,y,x+px(36),y+px(36),px(9),px(9));SetDCBrushColor(dc,RGB(100,132,133));for(int i=0;i<4;i++){int u=x+px(9+10*(i%2)),v=y+px(9+10*(i/2));Rectangle(dc,u,v,u+px(7),v+px(7));}}
        SetBkMode(dc,TRANSPARENT);SelectObject(dc,font);auto label=[&](wstring t,RECT rc,COLORREF c,UINT flags){SetTextColor(dc,c);DrawTextW(dc,t.c_str(),-1,&rc,DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS|flags);};
        int left=x+px(52),mid=(box.top+box.bottom)/2,right=box.right-px(138);
        label(r.name,{left,box.top,right,mid},RGB(22,57,58),DT_BOTTOM);label(r.purpose,{left,mid+px(2),right,box.bottom},RGB(83,105,107),DT_TOP);
        label(r.state+L"   ›",{right,box.top,box.right-px(14),r.personal.empty()?box.bottom:mid},RGB(22,100,88),DT_RIGHT|(r.personal.empty()?DT_VCENTER:DT_BOTTOM));
        if(!r.personal.empty())label(r.backup.empty()?L"停止开机打开":L"恢复开机打开",{right,mid+px(2),box.right-px(14),box.bottom},RGB(22,100,88),DT_RIGHT|DT_TOP);
        if(d->itemState&ODS_FOCUS)DrawFocusRect(dc,&box);RestoreDC(dc,save);return TRUE;}
    case WM_GETMINMAXINFO:((MINMAXINFO*)b)->ptMinTrackSize={px(660),px(440)};return 0;
    case WM_ERASEBKGND:{RECT r;GetClientRect(w,&r);FillRect((HDC)a,&r,paper);return 1;}
    case WM_CTLCOLORSTATIC:SetBkMode((HDC)a,TRANSPARENT);SetTextColor((HDC)a,RGB(19,73,72));return (LRESULT)paper;
    case WM_NOTIFY:{auto hdr=(NMHDR*)b;
        if(hdr->hwndFrom==list && (hdr->code==NM_CLICK||hdr->code==NM_RETURN)){
            int idx=ListView_GetNextItem(list,-1,LVNI_SELECTED);LVITEMW item={};item.mask=LVIF_PARAM;item.iItem=idx;
            if(idx>=0 && ListView_GetItem(list,&item)){auto& r=rows.at(item.lParam);
                wstring detail=r.name+L"\n\n用途："+r.purpose+L"\n登录时："+r.state+L"\n来源："+r.source+L"\n\n如果不熟悉这个应用，可以先保持原样。";
                if(!r.personal.empty()){
                    detail+=r.backup.empty()?L"\n\n停止开机打开？你仍可随时手动打开它。":L"\n\n恢复开机打开？下次登录将再次使用这个快捷方式。";
                    if(MessageBoxW(w,detail.c_str(),L"管理开机打开",MB_YESNO|MB_DEFBUTTON2)==IDYES)openAdvanced(r.personal,r.backup);
                }else{detail+=L"\n\n打开 Windows 的“启动应用”设置？";
                    if(MessageBoxW(w,detail.c_str(),L"查看来源",MB_YESNO|MB_DEFBUTTON2)==IDYES)ShellExecuteW(w,L"open",L"ms-settings:startupapps",nullptr,nullptr,SW_SHOWNORMAL);}}}
        break;}
    case WM_COMMAND:
        if(LOWORD(a)==1 && HIWORD(a)==EN_CHANGE && footer)filter();
        if(LOWORD(a)==2)refresh();
        if(LOWORD(a)==3)openAdvanced();
        if(LOWORD(a)==5)showAbout(w);return 0;
    case ADV_CLOSED:
        if(waitHandle)UnregisterWaitEx(waitHandle,INVALID_HANDLE_VALUE);waitHandle=nullptr;
        if(advancedProcess)CloseHandle(advancedProcess);advancedProcess=nullptr;
        EnableWindow(advancedBtn,TRUE);SetWindowTextW(advancedBtn,L"更多工具");refresh();return 0;
    case WM_DESTROY:
        if(waitHandle)UnregisterWaitEx(waitHandle,INVALID_HANDLE_VALUE);
        if(advancedProcess)CloseHandle(advancedProcess);
        DeleteObject(titleFont);DeleteObject(paper);DeleteObject(font);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int show){
    SetProcessDPIAware();dpi=GetDpiForSystem();CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&ic);
    WNDCLASSEXW wc={sizeof(wc)};wc.hInstance=h;wc.lpfnWndProc=proc;wc.lpszClassName=L"StartupDailyLite";wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=(HICON)LoadImageW(h,MAKEINTRESOURCEW(101),IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_SHARED);
    wc.hIconSm=(HICON)LoadImageW(h,MAKEINTRESOURCEW(101),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
    RegisterClassExW(&wc);
    WNDCLASSEXW aboutClass=wc;aboutClass.lpfnWndProc=aboutProc;aboutClass.lpszClassName=L"StartupDailyAbout";RegisterClassExW(&aboutClass);
    HWND w=CreateWindowW(wc.lpszClassName,L"启动项管家 · 新手预览",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,px(930),px(685),nullptr,nullptr,h,nullptr);
    if(!w)return 1;ShowWindow(w,show);SetFocus(searchBox);MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0){
        if(aboutWindow && (m.hwnd==aboutWindow || IsChild(aboutWindow,m.hwnd))){
            if(m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE){DestroyWindow(aboutWindow);continue;}
            if(IsDialogMessageW(aboutWindow,&m))continue;
        }
        if(m.hwnd==list && m.message==WM_KEYDOWN && m.wParam==VK_RETURN){
            NMHDR hit={list,4,NM_RETURN};SendMessageW(w,WM_NOTIFY,4,(LPARAM)&hit);continue;
        }
        if(m.message==WM_KEYDOWN && m.wParam==VK_F5){refresh();continue;}
        if(!IsDialogMessageW(w,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
    }CoUninitialize();return 0;
}