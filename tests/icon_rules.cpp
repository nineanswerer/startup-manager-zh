#include "../src/daily.cpp"
#include <cassert>
#include <filesystem>
#include <iostream>
namespace fs=std::filesystem;
void linkTo(const fs::path& link,const fs::path& target,const fs::path& icon){
    IShellLinkW* obj=nullptr;assert(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&obj))));
    assert(SUCCEEDED(obj->SetPath(target.c_str())));assert(SUCCEEDED(obj->SetIconLocation(icon.c_str(),0)));
    IPersistFile* file=nullptr;assert(SUCCEEDED(obj->QueryInterface(IID_PPV_ARGS(&file))));
    assert(SUCCEEDED(file->Save(link.c_str(),TRUE)));file->Release();obj->Release();
}
bool hasIcon(const Row& row){auto icon=applicationIcon(row);if(!icon)return false;DestroyIcon(icon);return true;}
int wmain(){
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    GUID id;assert(SUCCEEDED(CoCreateGuid(&id)));wchar_t unique[40];StringFromGUID2(id,unique,40);
    auto base=fs::temp_directory_path()/unique,menu=base/L"menu";
    fs::create_directories(menu);fs::create_directory(base/L"other");
    auto app=base/(wstring(unique)+L".exe"),other=base/L"other"/app.filename();
    fs::copy_file(L"out/icon_rules.exe",app);fs::copy_file(app,other); // test binary intentionally has no icon
    auto ico=base/L"custom.ico";fs::copy_file(L"assets/startup.ico",ico);
    Row row;row.name=L"Uncatalogued";identify(row,app);assert(row.iconExe==app && !hasIcon(row));
    auto original=base/L"startup.lnk";row.iconLink=original;linkTo(original,app,ico);
    assert(hasIcon(row));fs::remove(ico);assert(!hasIcon(row));fs::copy_file(L"assets/startup.ico",ico);
    linkTo(original,other,ico);assert(!hasIcon(row));row.iconLink.clear();
    auto shortcut=menu/L"Completely different display name.lnk";
    auto scan=[&](){rows={row};unsigned budget=32;matchMenu(menu,0,budget);return rows.front();};
    linkTo(shortcut,app,ico);assert(hasIcon(scan()));
    linkTo(shortcut,other,ico);assert(!hasIcon(scan()));
    linkTo(shortcut,app,ico);fs::remove(shortcut);assert(!hasIcon(scan()));
    assert(!resourceIcon(LR"(\\example.invalid\share\a.ico)",0));
    assert(!resourceIcon(L"relative.ico",0));assert(!resourceIcon(app.wstring()+L":stream",0));
    fs::remove(other);fs::remove(app);fs::remove(original);fs::remove(ico);fs::remove(menu);fs::remove(base/L"other");fs::remove(base);
    CoUninitialize();std::cout<<"PASS random executable, original icon, deleted icon, retargeted original, unrelated menu label, duplicate filename, removed menu link, UNC, relative path, ADS\n";
}
