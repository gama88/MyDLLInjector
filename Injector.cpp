/*
 * Advanced DLL Injector v2.0
 * Author: gama88
 * 
 * Features:
 * - Multiple injection methods (CreateRemoteThread, NtCreateThreadEx, QueueUserAPC)
 * - Command-line argument support
 * - Process enumeration/listing
 * - Colored console output
 * - Better error handling with detailed messages
 * - Architecture detection (x86/x64)
 * - Stealth mode option
 */

#include <iostream>
#include <Windows.h>
#include <TlHelp32.h>
#include <string>
#include <vector>
#include <iomanip>
#include <sstream>

// Console colors
enum ConsoleColor {
    COLOR_DEFAULT = 7,
    COLOR_RED = 12,
    COLOR_GREEN = 10,
    COLOR_YELLOW = 14,
    COLOR_CYAN = 11,
    COLOR_MAGENTA = 13,
    COLOR_WHITE = 15
};

// Injection methods
enum InjectionMethod {
    METHOD_CREATEREMOTETHREAD = 1,
    METHOD_NTCREATETHREADEX = 2,
    METHOD_QUEUEUSERAPC = 3
};

// Function pointer for NtCreateThreadEx
typedef NTSTATUS(NTAPI* pNtCreateThreadEx)(
    PHANDLE hThread,
    ACCESS_MASK DesiredAccess,
    PVOID ObjectAttributes,
    HANDLE ProcessHandle,
    PVOID lpStartAddress,
    PVOID lpParameter,
    ULONG Flags,
    SIZE_T StackZeroBits,
    SIZE_T SizeOfStackCommit,
    SIZE_T SizeOfStackReserve,
    PVOID lpBytesBuffer
);

class Console {
public:
    static void SetColor(ConsoleColor color) {
        SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
    }

    static void Print(const std::wstring& msg, ConsoleColor color = COLOR_DEFAULT) {
        SetColor(color);
        std::wcout << msg;
        SetColor(COLOR_DEFAULT);
    }

    static void PrintLine(const std::wstring& msg, ConsoleColor color = COLOR_DEFAULT) {
        Print(msg + L"\n", color);
    }

    static void Success(const std::wstring& msg) {
        Print(L"[+] ", COLOR_GREEN);
        PrintLine(msg, COLOR_WHITE);
    }

    static void Error(const std::wstring& msg) {
        Print(L"[-] ", COLOR_RED);
        PrintLine(msg, COLOR_WHITE);
    }

    static void Info(const std::wstring& msg) {
        Print(L"[*] ", COLOR_CYAN);
        PrintLine(msg, COLOR_WHITE);
    }

    static void Warning(const std::wstring& msg) {
        Print(L"[!] ", COLOR_YELLOW);
        PrintLine(msg, COLOR_WHITE);
    }
};

class Injector {
private:
    DWORD processId;
    HANDLE hProcess;
    std::wstring dllPath;
    InjectionMethod method;
    bool stealthMode;

    std::wstring GetLastErrorAsString() {
        DWORD error = GetLastError();
        if (error == 0) return L"No error";

        LPWSTR buffer = nullptr;
        FormatMessageW(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, error, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            (LPWSTR)&buffer, 0, NULL
        );

        std::wstring msg = buffer ? buffer : L"Unknown error";
        LocalFree(buffer);
        return msg;
    }

    bool IsProcess64Bit(HANDLE hProc) {
        BOOL isWow64 = FALSE;
        typedef BOOL(WINAPI* LPFN_ISWOW64PROCESS)(HANDLE, PBOOL);
        LPFN_ISWOW64PROCESS fnIsWow64Process = (LPFN_ISWOW64PROCESS)GetProcAddress(
            GetModuleHandleW(L"kernel32"), "IsWow64Process");

        if (fnIsWow64Process) {
            fnIsWow64Process(hProc, &isWow64);
        }

        SYSTEM_INFO sysInfo;
        GetNativeSystemInfo(&sysInfo);
        
        if (sysInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) {
            return !isWow64;  // If not WOW64, it's 64-bit
        }
        return false;  // 32-bit system
    }

    bool InjectViaCreateRemoteThread(LPVOID allocatedMem) {
        LPVOID loadLibraryAddr = (LPVOID)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
        if (!loadLibraryAddr) {
            Console::Error(L"Failed to get LoadLibraryW address");
            return false;
        }

        HANDLE hThread = CreateRemoteThread(hProcess, NULL, 0,
            (LPTHREAD_START_ROUTINE)loadLibraryAddr, allocatedMem, 0, NULL);

        if (!hThread) {
            Console::Error(L"CreateRemoteThread failed: " + GetLastErrorAsString());
            return false;
        }

        WaitForSingleObject(hThread, INFINITE);
        
        DWORD exitCode;
        GetExitCodeThread(hThread, &exitCode);
        CloseHandle(hThread);

        return exitCode != 0;
    }

    bool InjectViaNtCreateThreadEx(LPVOID allocatedMem) {
        HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
        if (!hNtdll) {
            Console::Error(L"Failed to get ntdll.dll handle");
            return false;
        }

        pNtCreateThreadEx NtCreateThreadEx = (pNtCreateThreadEx)GetProcAddress(hNtdll, "NtCreateThreadEx");
        if (!NtCreateThreadEx) {
            Console::Error(L"Failed to get NtCreateThreadEx address");
            return false;
        }

        LPVOID loadLibraryAddr = (LPVOID)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
        if (!loadLibraryAddr) {
            Console::Error(L"Failed to get LoadLibraryW address");
            return false;
        }

        HANDLE hThread = NULL;
        NTSTATUS status = NtCreateThreadEx(&hThread, THREAD_ALL_ACCESS, NULL, hProcess,
            loadLibraryAddr, allocatedMem, 0, 0, 0, 0, NULL);

        if (status != 0 || !hThread) {
            Console::Error(L"NtCreateThreadEx failed with status: " + std::to_wstring(status));
            return false;
        }

        WaitForSingleObject(hThread, INFINITE);
        CloseHandle(hThread);
        return true;
    }

    bool InjectViaQueueUserAPC(LPVOID allocatedMem) {
        LPVOID loadLibraryAddr = (LPVOID)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
        if (!loadLibraryAddr) {
            Console::Error(L"Failed to get LoadLibraryW address");
            return false;
        }

        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (hSnapshot == INVALID_HANDLE_VALUE) {
            Console::Error(L"Failed to create thread snapshot");
            return false;
        }

        THREADENTRY32 te32;
        te32.dwSize = sizeof(THREADENTRY32);
        bool injected = false;

        if (Thread32First(hSnapshot, &te32)) {
            do {
                if (te32.th32OwnerProcessID == processId) {
                    HANDLE hThread = OpenThread(THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te32.th32ThreadID);
                    if (hThread) {
                        if (QueueUserAPC((PAPCFUNC)loadLibraryAddr, hThread, (ULONG_PTR)allocatedMem)) {
                            injected = true;
                            Console::Info(L"APC queued to thread ID: " + std::to_wstring(te32.th32ThreadID));
                        }
                        CloseHandle(hThread);
                    }
                }
            } while (Thread32Next(hSnapshot, &te32));
        }

        CloseHandle(hSnapshot);
        
        if (!injected) {
            Console::Warning(L"No threads found for APC injection - DLL will load when a thread enters alertable state");
        }
        
        return injected;
    }

public:
    Injector() : processId(0), hProcess(NULL), method(METHOD_CREATEREMOTETHREAD), stealthMode(false) {}

    ~Injector() {
        if (hProcess) {
            CloseHandle(hProcess);
        }
    }

    void SetMethod(InjectionMethod m) { method = m; }
    void SetStealthMode(bool stealth) { stealthMode = stealth; }

    static DWORD GetProcessIdByName(const std::wstring& processName) {
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnapshot == INVALID_HANDLE_VALUE) {
            return 0;
        }

        PROCESSENTRY32W pe32;
        pe32.dwSize = sizeof(PROCESSENTRY32W);

        if (Process32FirstW(hSnapshot, &pe32)) {
            do {
                if (_wcsicmp(pe32.szExeFile, processName.c_str()) == 0) {
                    CloseHandle(hSnapshot);
                    return pe32.th32ProcessID;
                }
            } while (Process32NextW(hSnapshot, &pe32));
        }

        CloseHandle(hSnapshot);
        return 0;
    }

    static std::vector<std::pair<DWORD, std::wstring>> ListProcesses() {
        std::vector<std::pair<DWORD, std::wstring>> processes;
        
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnapshot == INVALID_HANDLE_VALUE) {
            return processes;
        }

        PROCESSENTRY32W pe32;
        pe32.dwSize = sizeof(PROCESSENTRY32W);

        if (Process32FirstW(hSnapshot, &pe32)) {
            do {
                processes.push_back({ pe32.th32ProcessID, pe32.szExeFile });
            } while (Process32NextW(hSnapshot, &pe32));
        }

        CloseHandle(hSnapshot);
        return processes;
    }

    bool AttachToProcess(DWORD pid) {
        processId = pid;
        
        DWORD access = PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | 
                       PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION | PROCESS_VM_READ;
        
        hProcess = OpenProcess(access, FALSE, processId);
        
        if (!hProcess) {
            Console::Error(L"Failed to open process: " + GetLastErrorAsString());
            return false;
        }

        bool is64 = IsProcess64Bit(hProcess);
        Console::Info(L"Target process architecture: " + std::wstring(is64 ? L"x64" : L"x86"));

        #ifdef _WIN64
        if (!is64) {
            Console::Warning(L"You're running 64-bit injector on 32-bit process!");
        }
        #else
        if (is64) {
            Console::Error(L"Cannot inject 32-bit DLL into 64-bit process!");
            CloseHandle(hProcess);
            hProcess = NULL;
            return false;
        }
        #endif

        return true;
    }

    bool AttachToProcess(const std::wstring& processName) {
        DWORD pid = GetProcessIdByName(processName);
        if (pid == 0) {
            Console::Error(L"Process not found: " + processName);
            return false;
        }
        Console::Success(L"Found process: " + processName + L" (PID: " + std::to_wstring(pid) + L")");
        return AttachToProcess(pid);
    }

    bool Inject(const std::wstring& dllPath) {
        if (!hProcess) {
            Console::Error(L"No process attached!");
            return false;
        }

        // Check if DLL exists
        DWORD fileAttr = GetFileAttributesW(dllPath.c_str());
        if (fileAttr == INVALID_FILE_ATTRIBUTES) {
            Console::Error(L"DLL file not found: " + dllPath);
            return false;
        }

        size_t pathSize = (dllPath.length() + 1) * sizeof(wchar_t);

        // Allocate memory in target process
        LPVOID allocatedMem = VirtualAllocEx(hProcess, NULL, pathSize, 
            MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

        if (!allocatedMem) {
            Console::Error(L"VirtualAllocEx failed: " + GetLastErrorAsString());
            return false;
        }

        Console::Info(L"Allocated " + std::to_wstring(pathSize) + L" bytes at 0x" + 
            std::to_wstring((uintptr_t)allocatedMem));

        // Write DLL path to allocated memory
        if (!WriteProcessMemory(hProcess, allocatedMem, dllPath.c_str(), pathSize, NULL)) {
            Console::Error(L"WriteProcessMemory failed: " + GetLastErrorAsString());
            VirtualFreeEx(hProcess, allocatedMem, 0, MEM_RELEASE);
            return false;
        }

        Console::Info(L"DLL path written to remote process memory");

        bool success = false;
        switch (method) {
            case METHOD_CREATEREMOTETHREAD:
                Console::Info(L"Using CreateRemoteThread injection...");
                success = InjectViaCreateRemoteThread(allocatedMem);
                break;
            case METHOD_NTCREATETHREADEX:
                Console::Info(L"Using NtCreateThreadEx injection...");
                success = InjectViaNtCreateThreadEx(allocatedMem);
                break;
            case METHOD_QUEUEUSERAPC:
                Console::Info(L"Using QueueUserAPC injection...");
                success = InjectViaQueueUserAPC(allocatedMem);
                break;
        }

        if (!stealthMode) {
            VirtualFreeEx(hProcess, allocatedMem, 0, MEM_RELEASE);
        }

        return success;
    }
};

void PrintBanner() {
    Console::SetColor(COLOR_MAGENTA);
    std::wcout << LR"(
    ____  __    __       ____        _           __            
   / __ \/ /   / /      /  _/___    (_)__  _____/ /_____  _____
  / / / / /   / /       / // __ \  / / _ \/ ___/ __/ __ \/ ___/
 / /_/ / /___/ /___   _/ // / / / / /  __/ /__/ /_/ /_/ / /    
/_____/_____/_____/  /___/_/ /_/_/ /\___/\___/\__/\____/_/     
                              /___/                            
)" << std::endl;
    Console::SetColor(COLOR_CYAN);
    std::wcout << L"                    Advanced DLL Injector v2.0" << std::endl;
    std::wcout << L"                         by gama88" << std::endl;
    Console::SetColor(COLOR_DEFAULT);
    std::wcout << std::endl;
}

void PrintHelp() {
    std::wcout << L"Usage: Injector.exe [options]" << std::endl;
    std::wcout << std::endl;
    std::wcout << L"Options:" << std::endl;
    std::wcout << L"  -p, --process <name>    Target process name (e.g., notepad.exe)" << std::endl;
    std::wcout << L"  -i, --pid <id>          Target process ID" << std::endl;
    std::wcout << L"  -d, --dll <path>        Path to DLL to inject" << std::endl;
    std::wcout << L"  -m, --method <1-3>      Injection method:" << std::endl;
    std::wcout << L"                            1 = CreateRemoteThread (default)" << std::endl;
    std::wcout << L"                            2 = NtCreateThreadEx" << std::endl;
    std::wcout << L"                            3 = QueueUserAPC" << std::endl;
    std::wcout << L"  -l, --list              List running processes" << std::endl;
    std::wcout << L"  -s, --stealth           Stealth mode (don't free allocated memory)" << std::endl;
    std::wcout << L"  -h, --help              Show this help message" << std::endl;
    std::wcout << std::endl;
    std::wcout << L"Examples:" << std::endl;
    std::wcout << L"  Injector.exe -p notepad.exe -d C:\\hook.dll" << std::endl;
    std::wcout << L"  Injector.exe --pid 1234 --dll C:\\hook.dll --method 2" << std::endl;
    std::wcout << std::endl;
}

void InteractiveMode() {
    Injector injector;
    
    std::wcout << std::endl;
    Console::Print(L"[1] ", COLOR_CYAN);
    std::wcout << L"Enter target process name: ";
    
    wchar_t processName[260];
    std::wcin.getline(processName, 260);

    if (!injector.AttachToProcess(processName)) {
        return;
    }

    Console::Print(L"[2] ", COLOR_CYAN);
    std::wcout << L"Enter full path to DLL: ";
    
    wchar_t dllPath[260];
    std::wcin.getline(dllPath, 260);

    Console::Print(L"[3] ", COLOR_CYAN);
    std::wcout << L"Select injection method:" << std::endl;
    std::wcout << L"    1. CreateRemoteThread (Classic, reliable)" << std::endl;
    std::wcout << L"    2. NtCreateThreadEx (Lower level, stealthier)" << std::endl;
    std::wcout << L"    3. QueueUserAPC (Very stealthy, requires alertable thread)" << std::endl;
    Console::Print(L"    Choice [1-3]: ", COLOR_WHITE);

    int methodChoice;
    std::wcin >> methodChoice;
    
    if (methodChoice >= 1 && methodChoice <= 3) {
        injector.SetMethod((InjectionMethod)methodChoice);
    }

    std::wcout << std::endl;
    if (injector.Inject(dllPath)) {
        Console::Success(L"DLL injected successfully!");
    } else {
        Console::Error(L"Injection failed!");
    }
}

int wmain(int argc, wchar_t* argv[]) {
    SetConsoleTitleW(L"Advanced DLL Injector v2.0");
    PrintBanner();

    // No arguments - interactive mode
    if (argc == 1) {
        InteractiveMode();
        std::wcout << std::endl;
        Console::Info(L"Press Enter to exit...");
        std::wcin.ignore();
        std::wcin.get();
        return 0;
    }

    // Parse command line arguments
    std::wstring processName;
    DWORD pid = 0;
    std::wstring dllPath;
    InjectionMethod method = METHOD_CREATEREMOTETHREAD;
    bool stealthMode = false;
    bool listProcesses = false;

    for (int i = 1; i < argc; i++) {
        std::wstring arg = argv[i];
        
        if (arg == L"-h" || arg == L"--help") {
            PrintHelp();
            return 0;
        }
        else if (arg == L"-l" || arg == L"--list") {
            listProcesses = true;
        }
        else if (arg == L"-s" || arg == L"--stealth") {
            stealthMode = true;
        }
        else if ((arg == L"-p" || arg == L"--process") && i + 1 < argc) {
            processName = argv[++i];
        }
        else if ((arg == L"-i" || arg == L"--pid") && i + 1 < argc) {
            pid = _wtoi(argv[++i]);
        }
        else if ((arg == L"-d" || arg == L"--dll") && i + 1 < argc) {
            dllPath = argv[++i];
        }
        else if ((arg == L"-m" || arg == L"--method") && i + 1 < argc) {
            int m = _wtoi(argv[++i]);
            if (m >= 1 && m <= 3) {
                method = (InjectionMethod)m;
            }
        }
    }

    // List processes
    if (listProcesses) {
        Console::Info(L"Running processes:");
        std::wcout << std::endl;
        std::wcout << std::left << std::setw(10) << L"PID" << L"Process Name" << std::endl;
        std::wcout << std::wstring(50, L'-') << std::endl;
        
        auto processes = Injector::ListProcesses();
        for (const auto& proc : processes) {
            std::wcout << std::left << std::setw(10) << proc.first << proc.second << std::endl;
        }
        return 0;
    }

    // Validate required arguments
    if ((processName.empty() && pid == 0) || dllPath.empty()) {
        Console::Error(L"Missing required arguments!");
        std::wcout << std::endl;
        PrintHelp();
        return 1;
    }

    // Perform injection
    Injector injector;
    injector.SetMethod(method);
    injector.SetStealthMode(stealthMode);

    bool attached = false;
    if (pid != 0) {
        Console::Info(L"Attaching to PID: " + std::to_wstring(pid));
        attached = injector.AttachToProcess(pid);
    } else {
        attached = injector.AttachToProcess(processName);
    }

    if (!attached) {
        return 1;
    }

    if (injector.Inject(dllPath)) {
        Console::Success(L"DLL injected successfully!");
        return 0;
    } else {
        Console::Error(L"Injection failed!");
        return 1;
    }
}
