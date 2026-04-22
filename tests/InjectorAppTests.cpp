#include <string>

#include "../Injector.h"


static int TestValidArgs()
{
    Injector app;
    DWORD pid = 0;
    std::wstring dllPath;
    std::string error;

    char arg0[] = "windows_dll_injector.exe";
    char arg1[] = "-pid";
    char arg2[] = "1234";
    char arg3[] = "-dll";
    char arg4[] = "C:\\temp\\sample.dll";
    char* argv[] = {arg0, arg1, arg2, arg3, arg4};

    const bool ok = Injector::TryParseArgs(5, argv, pid, dllPath, error);
    if (!ok || pid != 1234 || dllPath.empty())
    {
        return 1;
    }

    return 0;
}

static int TestRejectsUnknownFlag()
{
    DWORD pid = 0;
    std::wstring dllPath;
    std::string error;

    char arg0[] = "windows_dll_injector.exe";
    char arg1[] = "-x";
    char arg2[] = "1234";
    char arg3[] = "-dll";
    char arg4[] = "C:\\temp\\sample.dll";
    char* argv[] = {arg0, arg1, arg2, arg3, arg4};

    const bool ok = Injector::TryParseArgs(5, argv, pid, dllPath, error);
    return ok ? 1 : 0;
}

static int TestRejectsInvalidPid()
{
    DWORD pid = 0;
    std::wstring dllPath;
    std::string error;

    char arg0[] = "windows_dll_injector.exe";
    char arg1[] = "-pid";
    char arg2[] = "abc";
    char arg3[] = "-dll";
    char arg4[] = "C:\\temp\\sample.dll";
    char* argv[] = {arg0, arg1, arg2, arg3, arg4};

    const bool ok = Injector::TryParseArgs(5, argv, pid, dllPath, error);
    return ok ? 1 : 0;
}

static int TestMissingDllFlag()
{
    DWORD pid = 0;
    std::wstring dllPath;
    std::string error;

    char arg0[] = "windows_dll_injector.exe";
    char arg1[] = "-pid";
    char arg2[] = "1234";
    char* argv[] = {arg0, arg1, arg2};

    const bool ok = Injector::TryParseArgs(3, argv, pid, dllPath, error);
    return ok ? 1 : 0;
}

static int TestMissingPidFlag()
{
    DWORD pid = 0;
    std::wstring dllPath;
    std::string error;

    char arg0[] = "windows_dll_injector.exe";
    char arg1[] = "-dll";
    char arg2[] = "C:\\temp\\sample.dll";
    char* argv[] = {arg0, arg1, arg2};

    const bool ok = Injector::TryParseArgs(3, argv, pid, dllPath, error);
    return ok ? 1 : 0;
}

static int TestEmptyArgs()
{
    DWORD pid = 0;
    std::wstring dllPath;
    std::string error;

    char* argv[] = {nullptr};
    const bool ok = Injector::TryParseArgs(0, argv, pid, dllPath, error);
    return ok ? 1 : 0;
}

int main()
{
    int failures = 0;
    failures += TestValidArgs();
    failures += TestRejectsUnknownFlag();
    failures += TestRejectsInvalidPid();
    failures += TestMissingDllFlag();
    failures += TestMissingPidFlag();
    failures += TestEmptyArgs();
    return failures;
}
