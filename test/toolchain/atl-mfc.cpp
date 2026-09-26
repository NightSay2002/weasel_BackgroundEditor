#include <afxwin.h>
#include <atlbase.h>
#include <iostream>

int main() {
  CString text(_T("ATL/MFC v143 ready"));
  CComPtr<IUnknown> object;
  if (text.IsEmpty() || object) return 1;
  std::cout << "PASS ATL/MFC compile, link and run ("
            << sizeof(void*) * 8 << "-bit)\n";
  return 0;
}
