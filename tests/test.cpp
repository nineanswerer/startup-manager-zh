#include "../src/daily.cpp"
#include <cassert>
int main() {
    assert(contains(L"Sample Client", L"CLIENT"));
    assert(contains(L"示例应用", L"示例"));
    assert(!contains(L"Example", L"missing"));
    assert(contains(L"Example", L""));
    assert(describe(L"Example", L"sample.exe").find(L"待确认") != wstring::npos);
    assert(describe(L"OneDrive", L"").find(L"同步") != wstring::npos);
}
