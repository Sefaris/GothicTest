#include "ShutdownTrace.hpp"
#include <windows.h>

namespace gothicTest {
namespace {
// During process detach the CRT and the engine's allocators may be gone.
// Keep the handler's state in static storage and leave exception dispatch intact.
struct Location {
    DWORD address, base;
    wchar_t module[MAX_PATH];
};
struct Fault {
    DWORD operation, target, thread;
    Location instruction, candidates[8];
};
static_assert(sizeof(Location) == 528 && sizeof(Fault) == 4764);
Fault fault{};
wchar_t path[32768]{};
HANDLE request = nullptr, complete = nullptr;
volatile LONG captured = 0;

bool locate(DWORD address, Location& result, bool codeOnly) noexcept {
    MEMORY_BASIC_INFORMATION memory{};
    if (!VirtualQuery(reinterpret_cast<const void*>(address), &memory, sizeof memory) ||
        memory.Type != MEM_IMAGE || (codeOnly && !(memory.Protect & 0xf0))) return false;
    result.address = address;
    result.base = reinterpret_cast<DWORD>(memory.AllocationBase);
    wchar_t name[MAX_PATH]{};
    const auto size = GetModuleFileNameW(static_cast<HMODULE>(memory.AllocationBase), name, MAX_PATH);
    if (size && size < MAX_PATH) {
        DWORD start = size;
        while (start && name[start - 1] != L'\\') --start;
        for (DWORD i = start; i < size; ++i) result.module[i - start] = name[i];
    }
    return true;
}

LONG CALLBACK observe(EXCEPTION_POINTERS* info) noexcept {
    const auto& exception = *info->ExceptionRecord;
    if (exception.ExceptionCode != EXCEPTION_ACCESS_VIOLATION ||
        exception.NumberParameters < 2 || InterlockedExchange(&captured, 1))
        return EXCEPTION_CONTINUE_SEARCH;

    fault.instruction.address = reinterpret_cast<DWORD>(exception.ExceptionAddress);
    locate(fault.instruction.address, fault.instruction, false);
    fault.operation = exception.ExceptionInformation[0];
    fault.target = exception.ExceptionInformation[1];
    fault.thread = GetCurrentThreadId();
    // A 64-bit helper can capture the WOW64 wait stack instead of the original
    // x86 stack. Retain only possible return addresses in executable images.
    DWORD words[128]{};
    if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(info->ContextRecord->Esp),
                          words, sizeof words, nullptr)) {
        unsigned count = 0;
        for (const DWORD word : words) {
            if (word && locate(word, fault.candidates[count], true) && ++count == 8) break;
        }
    }
    const HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, &fault, sizeof fault, &written, nullptr);
        CloseHandle(file);
    }
    // The desktop helper writes the optional dump outside the failing process.
    if (request && complete && SetEvent(request)) WaitForSingleObject(complete, 4000);
    return EXCEPTION_CONTINUE_SEARCH;
}
}

void traceShutdown() noexcept {
    const auto length = GetEnvironmentVariableW(L"GOTHIC_TEST_FAULT", path, 32768);
    if (!length || length >= 32768) return;
    // The callback must stay mapped through the final DLL_PROCESS_DETACH.
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&observe), &self)) return;
    wchar_t id[33]{};
    if (GetEnvironmentVariableW(L"GOTHIC_TEST_SESSION", id, 33) == 32 &&
        GetEnvironmentVariableW(L"GOTHIC_TEST_MINIDUMP", nullptr, 0) > 1) {
        wchar_t name[80]{};
        wsprintfW(name, L"Local\\GothicTest-%s-dump", id);
        request = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
        wsprintfW(name, L"Local\\GothicTest-%s-done", id);
        complete = OpenEventW(SYNCHRONIZE, FALSE, name);
    }
    AddVectoredExceptionHandler(1, observe);
}
}
