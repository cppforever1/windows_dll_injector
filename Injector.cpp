

#include <Windows.h>
#include <TlHelp32.h>
#include <winternl.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <vector>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include "Injector.h"
#include "ScopedHandle.hpp"


// Safer alternatives to the old macros
inline DWORD deref32(const void* ptr) noexcept {
    return *reinterpret_cast<const DWORD*>(ptr);
}
inline WORD deref16(const void* ptr) noexcept {
    return *reinterpret_cast<const WORD*>(ptr);
}


InjectorError Injector::Inject(int argc, char **argv)
{
    std::string parseError;

    if (!loggerInitialized_)
    {
        loggerInitialized_ = InitializeLogger();
        if (!loggerInitialized_)
        {
            return InjectorError::LoggerInitializationError;
        }
    }

    if (!TryParseArgs(argc, argv, targetProcessId_, dllFilePath_, parseError))
    {
        spdlog::error(parseError);
        PrintUsage();
        return InjectorError::InvalidArguments;
    }

    return Inject(targetProcessId_, dllFilePath_);
}

InjectorError Injector::Inject(DWORD pid, const std::wstring &dllPath)
{
    
    if (!IsProcessRunning(targetProcessId_))
    {
        spdlog::error("Target process with ID {} is not running.", targetProcessId_);
        return InjectorError::ProcessNotFound;
    }
        
    if (!IsFileExists(dllFilePath_))
    {
        spdlog::error("DLL file '{}' does not exist.", Narrow(dllFilePath_));
        return InjectorError::FileNotFound;
    }
        
    targetProcessId_ = pid;
    dllFilePath_ = dllPath;

    spdlog::info("[*] Starting DLL injection...");
    spdlog::info("[*] Target Process ID: {}", targetProcessId_);
    spdlog::info("[*] DLL Path: {}", Narrow(dllFilePath_));

    // Open the DLL file to read its content
    ScopedHandle file(CreateFileW(dllFilePath_.c_str(), GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL));
    
    if (file.Get() == INVALID_HANDLE_VALUE)
    {
        ResetState();
        LogWin32Error("Failed to open the DLL file");
        return InjectorError::FailedToOpenDllFile;
    }

    // Get the size of the DLL file
    DWORD dllLength = GetFileSize(file.Get(), NULL);

    if (dllLength == INVALID_FILE_SIZE || dllLength == 0)
    {
        ResetState();
        LogWin32Error("Failed to get DLL file size");
        return InjectorError::FailedToGetDllFileSize;
    }

    DWORD bytesRead = 0;
    std::vector<unsigned char> dllBuffer(dllLength);

    // Read the DLL content into memory
    if (!ReadFile(file.Get(), dllBuffer.data(), dllLength, &bytesRead, NULL) || bytesRead != dllLength)
    {
        ResetState();

        LogWin32Error("Failed to read DLL content");
        return InjectorError::FailedToReadDllFile;

    }

    // Open the target process with necessary permissions
    ScopedHandle targetProcess(OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE,
        targetProcessId_));

    if (!targetProcess.Get())
    {
        ResetState();
        LogWin32Error("Failed to open target process");
        return InjectorError::FailedToOpenTargetProcess;
    }

    // Load the DLL into the target process using a remote thread
    ScopedHandle thread(LoadRemoteLibraryR(targetProcess.Get(), dllBuffer.data(), dllLength, NULL));

    if (!thread.Get())
    {
        ResetState();
        LogWin32Error("Failed to start remote loader");
        return InjectorError::FailedToStartRemoteLoader;
    }

    // Wait for the remote thread to complete the DLL loading
    WaitForSingleObject(thread.Get(), INFINITE);
    
    spdlog::info("[+] Injection routine completed for process {}.", targetProcessId_);
    
    return InjectorError::Success;
}

bool Injector::TryParseArgs(
    int argc,
    char **argv,
    DWORD &targetProcessId,
    std::wstring &dllFilePath,
    std::string &errorMessage)
{
    targetProcessId = 0;
    dllFilePath.clear();

    if (argc != 5)
    {
        errorMessage = "Expected exactly: -pid <process_id> -dll <dll_path>.";
        return false;
    }

    bool sawPid = false;
    bool sawDll = false;

    for (int i = 1; i < argc; ++i)
    {
        if (_stricmp(argv[i], "-pid") == 0)
        {
            if (sawPid || i + 1 >= argc)
            {
                errorMessage = "Invalid or duplicate -pid argument.";
                return false;
            }

            char *endPtr = nullptr;
            errno = 0;
            unsigned long parsed = std::strtoul(argv[i + 1], &endPtr, 10);
            if (errno != 0 || endPtr == argv[i + 1] || *endPtr != '\0' || parsed == 0 || parsed > MAXDWORD)
            {
                errorMessage = "PID must be a valid positive integer in DWORD range.";
                return false;
            }

            targetProcessId = static_cast<DWORD>(parsed);
            sawPid = true;
            ++i;
            continue;
        }

        if (_stricmp(argv[i], "-dll") == 0)
        {
            if (sawDll || i + 1 >= argc)
            {
                errorMessage = "Invalid or duplicate -dll argument.";
                return false;
            }

            dllFilePath = ConvertToWide(argv[i + 1]);
            if (dllFilePath.empty())
            {
                errorMessage = "DLL path must not be empty.";
                return false;
            }

            sawDll = true;
            ++i;
            continue;
        }

        errorMessage = std::string("Unknown argument: ") + argv[i];
        return false;
    }

    if (!sawPid || !sawDll)
    {
        errorMessage = "Both -pid and -dll are required.";
        return false;
    }

    return true;
}

void Injector::PrintUsage()
{
    spdlog::info("Usage:");
    spdlog::info("  windows_dll_injector -pid <process_id> -dll <dll_path>");
}

bool Injector::IsProcessRunning(DWORD pid) const
{
    ScopedHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    
    if (snapshot.Get() == INVALID_HANDLE_VALUE)
    {
        LogWin32Error("Could not create process snapshot");
        return false;
    }

    PROCESSENTRY32 entry = {sizeof(PROCESSENTRY32)};
    if (!Process32First(snapshot.Get(), &entry))
    {
        LogWin32Error("Could not read first process entry");
        return false;
    }

    do
    {
        if (entry.th32ProcessID == pid)
        {
            return true;
        }
    } while (Process32Next(snapshot.Get(), &entry));

    return false;
}

bool Injector::IsFileExists(const std::wstring &filePath)
{
    DWORD attr = GetFileAttributesW(filePath.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

void Injector::ResetState()
{
    targetProcessId_ = 0;
    dllFilePath_.clear();
}

bool Injector::InitializeLogger()
{
    try
    {
        std::error_code ec;
        std::filesystem::create_directories("logs", ec);

        auto consoleSink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        consoleSink->set_level(spdlog::level::info);
        consoleSink->set_pattern("[%^%l%$] %v");

        auto fileSink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("logs/injector.log", true);
        fileSink->set_level(spdlog::level::trace);

        auto logger = std::make_shared<spdlog::logger>("multi_sink", spdlog::sinks_init_list{consoleSink, fileSink});
        logger->set_level(spdlog::level::debug);
        spdlog::set_default_logger(logger);
        return true;
    }
    catch (const std::exception &)
    {
        return false;
    }
}

std::wstring Injector::ConvertToWide(const char *value)
{
    if (!value)
    {
        return {};
    }

    int size = MultiByteToWideChar(CP_UTF8, 0, value, -1, NULL, 0);
    if (size <= 0)
    {
        size = MultiByteToWideChar(CP_ACP, 0, value, -1, NULL, 0);
        if (size <= 0)
        {
            return {};
        }

        std::wstring result(size - 1, L'\0');
        MultiByteToWideChar(CP_ACP, 0, value, -1, result.data(), size);
        return result;
    }

    std::wstring result(size - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value, -1, result.data(), size);
    return result;
}

std::string Injector::Narrow(const std::wstring &value)
{
    if (value.empty())
    {
        return {};
    }

    int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, NULL, 0, NULL, NULL);
    if (size <= 0)
    {
        return {};
    }

    std::string result(size - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, result.data(), size, NULL, NULL);
    return result;
}

DWORD Injector::GetReflectiveLoaderOffset(void *reflectiveDllBuffer)
{
    // Parse the DLL's export directory to find the offset of the ReflectiveLoader function

    // The base address of the DLL in memory is the start of the buffer we loaded it into
    UINT_PTR baseAddress = (UINT_PTR)reflectiveDllBuffer;

    // Get the export directory from the PE headers to locate the exported functions
    UINT_PTR exportDir = baseAddress + ((PIMAGE_DOS_HEADER)baseAddress)->e_lfanew;

    // The export directory is located in the DataDirectory array of the Optional Header, so we need to calculate its offset
    UINT_PTR nameArray = (UINT_PTR) & ((PIMAGE_NT_HEADERS)exportDir)->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

    // The export directory contains the addresses of the exported function names, their corresponding function addresses, and their ordinals. We need to iterate through the exported names to find "ReflectiveLoader" and get its address.
    exportDir = baseAddress + Rva2Offset(((PIMAGE_DATA_DIRECTORY)nameArray)->VirtualAddress, baseAddress);

    // Get the arrays of exported function names, their corresponding addresses, and their ordinals from the export directory
    nameArray = baseAddress + Rva2Offset(((PIMAGE_EXPORT_DIRECTORY)exportDir)->AddressOfNames, baseAddress);

    // The address array contains the RVAs of the exported functions, and the name ordinals array contains the indices that map exported names to their corresponding function addresses. We will use these to find the RVA of the ReflectiveLoader function.
    UINT_PTR addressArray = baseAddress + Rva2Offset(((PIMAGE_EXPORT_DIRECTORY)exportDir)->AddressOfFunctions, baseAddress);

    // The name ordinals array contains 16-bit values that are indices into the address array, so we need to calculate its offset as well
    UINT_PTR nameOrdinals = baseAddress + Rva2Offset(((PIMAGE_EXPORT_DIRECTORY)exportDir)->AddressOfNameOrdinals, baseAddress);

    // The number of exported names is given by the NumberOfNames field in the export directory, so we will iterate through that many entries in the name array to find "ReflectiveLoader"
    DWORD counter = ((PIMAGE_EXPORT_DIRECTORY)exportDir)->NumberOfNames;
    
    // Iterate through the exported function names to find "ReflectiveLoader" and return its corresponding RVA from the address array
    while (counter--)
    {
        // Get the name of the exported function from the name array using the current index, and compare it to "ReflectiveLoader". If it matches, we will use the corresponding ordinal to get the RVA of the function from the address array.
        char *exportedName = (char *)(baseAddress + Rva2Offset(deref32(reinterpret_cast<const void*>(nameArray)), baseAddress));

        // If the exported name matches "ReflectiveLoader", we will calculate its RVA using the corresponding ordinal from the name ordinals array to index into the address array, and return that RVA as the offset of the ReflectiveLoader function within the DLL.
        if (strstr(exportedName, "ReflectiveLoader") != NULL)
        {
            // The name ordinals array contains 16-bit values that are indices into the address array, so we need to multiply the ordinal by the size of a DWORD to get the correct offset in the address array. Then we will add that offset to the base address of the DLL to get the RVA of the ReflectiveLoader function, and convert that RVA to a file offset using our Rva2Offset function before returning it.
            addressArray = baseAddress + Rva2Offset(((PIMAGE_EXPORT_DIRECTORY)exportDir)->AddressOfFunctions, baseAddress);
            addressArray += (deref16(reinterpret_cast<const void*>(nameOrdinals)) * sizeof(DWORD));
           
            // The value at this address is the RVA of the ReflectiveLoader function, so we will convert that RVA to a file offset and return it as the result.
            DWORD offset = Rva2Offset(deref32(reinterpret_cast<const void*>(addressArray)), baseAddress);

            spdlog::debug("Found ReflectiveLoader at RVA 0x{:08X}, file offset 0x{:08X}.", deref32(reinterpret_cast<const void*>(addressArray)), offset);

            return offset;
        }

        // Move to the next exported name and its corresponding ordinal for the next iteration of the loop
        nameArray += sizeof(DWORD);
        nameOrdinals += sizeof(WORD);
    }

    spdlog::error("ReflectiveLoader function not found in the DLL exports.");

    return 0;
}

DWORD Injector::Rva2Offset(DWORD rva, UINT_PTR baseAddress)
{
    // Get the NT headers and section headers to convert the RVA to a file offset
    PIMAGE_NT_HEADERS ntHeaders = (PIMAGE_NT_HEADERS)(baseAddress + ((PIMAGE_DOS_HEADER)baseAddress)->e_lfanew);

    // The section headers immediately follow the NT headers in the PE file structure
    PIMAGE_SECTION_HEADER sectionHeader = (PIMAGE_SECTION_HEADER)((UINT_PTR)(&ntHeaders->OptionalHeader) + ntHeaders->FileHeader.SizeOfOptionalHeader);

    if (rva < sectionHeader[0].PointerToRawData)
    {
        spdlog::warn("RVA 0x{:08X} is before the first section. Returning RVA as offset.", rva);
        return rva;
    }

    // Iterate through the section headers to find which section contains the RVA and calculate the corresponding file offset
    for (WORD index = 0; index < ntHeaders->FileHeader.NumberOfSections; ++index)
    {
        const DWORD sectionStart = sectionHeader[index].VirtualAddress;
        const DWORD sectionEnd = sectionStart + sectionHeader[index].SizeOfRawData;

        // Check if the RVA falls within the current section's virtual address range
        if (rva >= sectionStart && rva < sectionEnd)
        {
            spdlog::debug("RVA 0x{:08X} belongs to section '{}'. Calculating file offset.", rva, std::string((char *)sectionHeader[index].Name, strnlen((char *)sectionHeader[index].Name, IMAGE_SIZEOF_SHORT_NAME)));
            return rva - sectionStart + sectionHeader[index].PointerToRawData;
        }
    }

    spdlog::warn("RVA 0x{:08X} does not belong to any section. Returning 0.", rva);
    return 0;
}

HANDLE Injector::LoadRemoteLibraryR(HANDLE process, void *buffer, DWORD length, void *parameter)
{
    // Get the offset of the ReflectiveLoader function in the DLL
    DWORD offset = GetReflectiveLoaderOffset(buffer);

    if (!offset)
    {
        spdlog::error("Failed to find ReflectiveLoader offset in the DLL.");
        return nullptr;
    }

    // Allocate memory in the target process for the DLL
    void *remoteBuffer = VirtualAllocEx(process, NULL, length, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);

    if (!remoteBuffer)
    {
        spdlog::error("Failed to allocate memory in the target process.");
        return nullptr;
    }

    // Put the DLL path into the address space of the target process
    if (!WriteProcessMemory(process, remoteBuffer, buffer, length, NULL))
    {
        spdlog::error("Failed to write DLL into the target process memory.");
        return nullptr;
    }

    DWORD threadId = 0;

    // Calculate the address of the ReflectiveLoader function in the target process
    LPTHREAD_START_ROUTINE reflectiveLoader = (LPTHREAD_START_ROUTINE)((ULONG_PTR)remoteBuffer + offset);

    // Use 0 for the stack size to let the system use the default size for the executable
    auto threadHandle = CreateRemoteThread(process, NULL, 0, reflectiveLoader, parameter, 0, &threadId);

    if (!threadHandle)
    {
        spdlog::error("Failed to create remote thread in the target process.");
        return nullptr;
    }

    spdlog::info("[+] Remote thread created with ID {} to execute ReflectiveLoader.", threadId);

    return threadHandle;
}

void Injector::LogWin32Error(const char *message, DWORD errorCode)
{
    spdlog::error("{} (GetLastError=0x{:08X})", message, errorCode);
}
