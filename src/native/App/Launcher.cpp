#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <string>
#include <vector>

namespace {
struct Process final {
    PROCESS_INFORMATION value{};
    ~Process(){if(value.hThread)CloseHandle(value.hThread);if(value.hProcess)CloseHandle(value.hProcess);}
};
int fail(const wchar_t* message) {
    MessageBoxW(nullptr,message,L"NoLimit",MB_OK|MB_ICONERROR);
    return 1;
}
}

// This entry point has only Windows system imports. Runtime dependencies live
// beside the engine, where the Windows loader resolves them before its main().
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    std::vector<wchar_t> buffer(32768);
    const DWORD length=GetModuleFileNameW(nullptr,buffer.data(),static_cast<DWORD>(buffer.size()));
    if(!length || length>=buffer.size())return fail(L"Impossible de localiser NoLimit.exe.");
    const std::wstring executable(buffer.data(),length);
    const auto separator=executable.find_last_of(L"\\/");
    if(separator==std::wstring::npos)return fail(L"Dossier NoLimit introuvable.");
    const auto home=executable.substr(0,separator);
    const auto engine=home+L"\\runtime\\NoLimit.Engine.exe";
    if(GetFileAttributesW(engine.c_str())==INVALID_FILE_ATTRIBUTES)
        return fail(L"Le dossier runtime est manquant. Conservez NoLimit.exe avec runtime et models.");

    // Preserve the original argument tail, including quotes and empty values.
    const wchar_t* tail=GetCommandLineW();
    if(*tail==L'"'){++tail;while(*tail && *tail!=L'"')++tail;if(*tail)++tail;}
    else while(*tail && *tail!=L' ' && *tail!=L'\t')++tail;
    const std::wstring command=L"\""+engine+L"\""+tail;
    std::vector<wchar_t> mutable_command(command.begin(),command.end());mutable_command.push_back(L'\0');
    if(!SetEnvironmentVariableW(L"NOLIMIT_HOME",home.c_str()))return fail(L"Impossible de preparer le moteur.");
    STARTUPINFOW startup{};startup.cb=sizeof(startup);Process process;
    if(!CreateProcessW(engine.c_str(),mutable_command.data(),nullptr,nullptr,FALSE,0,nullptr,
                       home.c_str(),&startup,&process.value))
        return fail(L"Impossible de lancer le moteur. Verifiez le dossier runtime et ses DLL.");
    if(WaitForSingleObject(process.value.hProcess,INFINITE)!=WAIT_OBJECT_0)return 1;
    DWORD code=1;GetExitCodeProcess(process.value.hProcess,&code);
    return static_cast<int>(code);
}
