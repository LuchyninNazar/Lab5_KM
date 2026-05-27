#include <windows.h>
#include <iostream>
#include <string>
#include <vector>

struct SharedData {
    long globalCounter;
};

void run_process_logic(bool is_victim) {
    const char* memName = "Local\\SharedMem";
    const char* mutexName = "Local\\Mutex";

    if (is_victim) {
        SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
    }
    else {
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    }

    HANDLE hMapFile = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, memName);
    if (!hMapFile) {
        std::cerr << "Could not open mapping." << std::endl;
        return;
    }

    SharedData* pData = (SharedData*)MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedData));
    HANDLE hMutex = OpenMutexA(MUTEX_ALL_ACCESS, FALSE, mutexName);

    if (!hMutex) {
        std::cerr << "Could not open mutex." << std::endl;
        return;
    }

    std::string title = is_victim ? "[VICTIM]" : "[PROCESS]";
    std::cout << title << " started. ID: " << GetCurrentProcessId()
        << " | Priority: " << (is_victim ? "IDLE" : "HIGH") << std::endl;

    long long access_count = 0;

    while (true)
    {
        DWORD waitTime = is_victim ? 5 : INFINITE;
        DWORD waitResult = WaitForSingleObject(hMutex, waitTime);

        if (waitResult == WAIT_OBJECT_0) {
            pData->globalCounter++;
            access_count++;

            std::cout << title << " ID:" << GetCurrentProcessId()
                << " | Access #" << access_count
                << " | Global: " << pData->globalCounter << std::endl;

            if (is_victim) {
                Sleep(100);
            }

            ReleaseMutex(hMutex);

            if (is_victim) {
                Sleep(200);
            }
        }
        else if (waitResult == WAIT_TIMEOUT) {
            if (is_victim) {
                std::cout << title << "Postponement" << std::endl;
            }
        }
    }

    UnmapViewOfFile(pData);
    CloseHandle(hMapFile);
    CloseHandle(hMutex);
}

void spawn_child(const char* arg, const char* exePath) {
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    std::string command = std::string(exePath) + " " + arg;

    if (CreateProcessA(NULL, (LPSTR)command.c_str(), NULL, NULL, FALSE,
        CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

int main(int argc, char* argv[]) {
    if (argc > 1) {
        run_process_logic(std::string(argv[1]) == "victim");
        return 0;
    }

    SetPriorityClass(GetCurrentProcess(), REALTIME_PRIORITY_CLASS);

    const char* memName = "Local\\SharedMem";
    const char* mutexName = "Local\\Mutex";

    HANDLE hMapFile = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(SharedData), memName);
    SharedData* pData = (SharedData*)MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedData));
    pData->globalCounter = 0;

    HANDLE hMutex = CreateMutexA(NULL, FALSE, mutexName);

    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    int numCores = sysInfo.dwNumberOfProcessors;

    std::cout << "logical cores: " << numCores << std::endl;
    std::cout << "Spawning " << numCores + 4 << "processes to saturate all cores..." << std::endl;

    for (int i = 0; i < (numCores + 4); i++) {
        spawn_child("process", argv[0]);
    }

    Sleep(3000);

    std::cout << "Spawning the victim now..." << std::endl;
    spawn_child("victim", argv[0]);

    while (true) {
        system("cls");
        std::cout << "----------------------------" << std::endl;
        std::cout << "Global counter: " << pData->globalCounter << std::endl;
        std::cout << "Threads active: " << numCores + 5 << " (Process + Victim)" << std::endl;
        std::cout << "Target: Total Indefinite Postponement." << std::endl;
        Sleep(1000);
    }

    return 0;
}