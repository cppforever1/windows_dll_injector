#pragma once

#include <Windows.h>
#include <string>

enum class InjectorError
{
    Success = 0,
    InvalidArguments,
    ProcessNotFound,
    FileNotFound,
    MemoryError,
    InjectionError,
    LoggerInitializationError,
    FailedToOpenDllFile,
    FailedToGetDllFileSize,
    FailedToReadDllFile,
    FailedToOpenTargetProcess,
    FailedToStartRemoteLoader
};

class Injector
{
public:
    Injector() = default;

    // using command-line arguments for simplicity, but these could be replaced with a more robust configuration system if desired
    InjectorError Inject(int argc, char **argv);

    // injects the specified DLL into the target process identified by PID and returns an error code indicating the result
    InjectorError Inject(DWORD pid, const std::wstring &dllPath);

    // Parses command-line arguments to extract the target process ID and DLL file path, returning true on success or false on failure with an error message
    static bool TryParseArgs(
        int argc,
        char **argv,
        DWORD &targetProcessId,
        std::wstring &dllFilePath,
        std::string &errorMessage);

private:
    void ResetState();

    bool InitializeLogger();
    bool IsProcessRunning(DWORD pid) const;
    
    static void PrintUsage();
    static bool IsFileExists(const std::wstring &filePath);

    static std::wstring ConvertToWide(const char *value);
    static std::string Narrow(const std::wstring &value);

    // Helper functions for reflective DLL injection
    // Get the offset of the ReflectiveLoader function within the DLL buffer
    static DWORD GetReflectiveLoaderOffset(void *reflectiveDllBuffer);
    // Convert a Relative Virtual Address (RVA) to a file offset based on the DLL's base address
    static DWORD Rva2Offset(DWORD rva, UINT_PTR baseAddress);
    // Load the DLL into the target process using a remote thread and return a handle to the thread
    static HANDLE LoadRemoteLibraryR(HANDLE process, void *buffer, DWORD length, void *parameter);
    // Log a Win32 error message along with the corresponding error code
    static void LogWin32Error(const char *message, DWORD errorCode = GetLastError());

    DWORD targetProcessId_ = 0;
    bool loggerInitialized_ = false;
    std::wstring dllFilePath_;
};