#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <string>

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
  wchar_t module[MAX_PATH]{};
  if(GetModuleFileNameW(nullptr,module,MAX_PATH)==0)return 1;
  const std::filesystem::path root=std::filesystem::path(module).parent_path();
  const std::filesystem::path script=root/L"scripts"/L"run_cpp.ps1";
  if(!std::filesystem::exists(script)){
    MessageBoxW(nullptr,L"scripts\\run_cpp.ps1 was not found.",L"MRZH",MB_OK|MB_ICONERROR);
    return 2;
  }
  const std::wstring parameters=L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \""+script.wstring()+L"\"";
  const auto result=reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",L"powershell.exe",parameters.c_str(),root.c_str(),SW_HIDE));
  if(result<=32){MessageBoxW(nullptr,L"Failed to start the control panel.",L"MRZH",MB_OK|MB_ICONERROR);return 3;}
  return 0;
}
