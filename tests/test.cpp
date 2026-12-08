#include "../src/daily.cpp"
#include <cassert>
int main() {
    assert(contains(L"Sample Client", L"CLIENT"));
    assert(contains(L"示例应用", L"示例"));
    assert(!contains(L"Example", L"missing"));
    assert(contains(L"Example", L""));
    Row row;
    identify(row,L"");
    assert(row.purpose==L"用途还无法确认");
}
