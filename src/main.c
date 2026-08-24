#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601

#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <shlobj.h>
#include <strsafe.h>
#include <windowsx.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "resource.h"

#define APP_TITLE L"TUF Light Control"
#define MUTEX_NAME L"Local\\TufLightControl.Operation.v1"
#define GUI_MUTEX_NAME L"Local\\TufLightControl.Gui.v1"
#define GUI_CLASS_NAME L"TufLightControl.Window.v2"
#define SERVER_NAME L"127.0.0.1"
#define SERVER_PORT 27339
#define API_ROOT L"/AuraSDK"
#define API_DEVICES L"/AuraSDK/AuraDevice"
#define GAME_SDK_SERVICE_NAME L"GameSDK Service"
#define MAX_RESPONSE_BYTES (1024u * 1024u)
#define WM_GUI_JOB_DONE (WM_APP + 1)
#define WM_GUI_START (WM_APP + 2)
#define GUI_RETRY_TIMER 1u
#define GUI_ID_HOST_SWITCH 1001
#define GUI_ID_ACTION_BUTTON 1003

enum ExitCode {
    EXIT_OK = 0,
    EXIT_ERROR = 2,
    EXIT_BUSY = 3,
    EXIT_STATUS_ON = 10,
    EXIT_STATUS_OFF = 11,
    EXIT_STATUS_EXTERNAL = 12
};

enum Action {
    ACTION_GUI,
    ACTION_TOGGLE,
    ACTION_ON,
    ACTION_OFF,
    ACTION_STATUS,
    ACTION_RELEASE,
    ACTION_HELP,
    ACTION_VERSION
};

typedef struct AppOptions {
    enum Action action;
    BOOL quiet;
    BOOL valid;
} AppOptions;

typedef struct HttpResponse {
    DWORD status_code;
    char *body;
    DWORD body_length;
    int aura_result;
} HttpResponse;

typedef struct AuraClient {
    HINTERNET session;
    HINTERNET connection;
} AuraClient;

typedef struct ServiceIdentity {
    DWORD process_id;
    ULONGLONG process_started;
} ServiceIdentity;

enum MarkerState {
    MARKER_NONE,
    MARKER_AMBIGUOUS,
    MARKER_OWNED_PENDING,
    MARKER_OWNED_OFF,
    MARKER_UNTRUSTED
};

enum GameSdkAvailability {
    GAME_SDK_QUERY_ERROR,
    GAME_SDK_MISSING,
    GAME_SDK_STOPPED,
    GAME_SDK_STARTING,
    GAME_SDK_RUNNING
};

enum GuiDisplayState {
    GUI_STATE_CHECKING,
    GUI_STATE_ON,
    GUI_STATE_OFF,
    GUI_STATE_BUSY,
    GUI_STATE_OTHER_BUSY,
    GUI_STATE_EXTERNAL,
    GUI_STATE_AMBIGUOUS,
    GUI_STATE_RECOVERY_NEEDED,
    GUI_STATE_SERVICE_MISSING,
    GUI_STATE_SERVICE_STOPPED,
    GUI_STATE_SERVICE_STARTING,
    GUI_STATE_ENDPOINT_UNAVAILABLE,
    GUI_STATE_ERROR
};

enum GuiJobKind {
    GUI_JOB_STATUS,
    GUI_JOB_TURN_ON,
    GUI_JOB_TURN_OFF,
    GUI_JOB_FORCE_RELEASE,
    GUI_JOB_REPAIR_SERVICE
};

typedef struct GuiJobResult {
    enum GuiDisplayState state;
    enum GuiJobKind job;
    DWORD win32_error;
    int controller_result;
    BOOL repair_cancelled;
} GuiJobResult;

typedef struct GuiJobContext {
    HWND window;
    enum GuiJobKind job;
} GuiJobContext;

typedef struct GuiWindowState {
    enum GuiDisplayState display_state;
    enum GuiJobKind active_job;
    BOOL lights_on;
    BOOL busy;
    BOOL close_when_idle;
    UINT dpi;
    HFONT title_font;
    HFONT body_font;
    HFONT detail_font;
    HWND host_switch;
    HWND action_button;
    WCHAR status_text[320];
} GuiWindowState;

static const char *const HOST_DEVICE_NAMES[] = {
    "Motherboard",
    "Motherboard_LED_Strip",
    "VGA",
    "Dram",
    "Chassis",
    "WaterCooler",
    "ALLInOnePC"
};

static const size_t HOST_DEVICE_COUNT =
    sizeof(HOST_DEVICE_NAMES) / sizeof(HOST_DEVICE_NAMES[0]);

static void ShowText(BOOL quiet, UINT icon, LPCWSTR text)
{
    if (!quiet) {
        MessageBoxW(NULL, text, APP_TITLE, MB_OK | icon | MB_SETFOREGROUND);
    }
}

static void ShowWin32Error(BOOL quiet, LPCWSTR context, DWORD error)
{
    WCHAR system_message[512];
    WCHAR message[900];
    DWORD length;

    if (quiet) {
        return;
    }

    system_message[0] = L'\0';
    if (error == ERROR_WINHTTP_CANNOT_CONNECT) {
        StringCchCopyW(
            system_message,
            sizeof(system_message) / sizeof(system_message[0]),
            L"ASUS GameSDK Service 未运行或本地灯控端口不可用。"
            L"请打开图形界面使用“重新启动 ASUS 服务”。");
        length = (DWORD)lstrlenW(system_message);
    } else {
        length = FormatMessageW(
            FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL,
            error,
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            system_message,
            (DWORD)(sizeof(system_message) / sizeof(system_message[0])),
            NULL);
    }

    if (length == 0) {
        StringCchPrintfW(system_message,
                         sizeof(system_message) / sizeof(system_message[0]),
                         L"Windows error %lu", error);
    }

    StringCchPrintfW(message,
                     sizeof(message) / sizeof(message[0]),
                     L"%s\n\n%s",
                     context,
                     system_message);
    ShowText(FALSE, MB_ICONERROR, message);
}

static LPCWSTR AuraResultDescription(int result)
{
    switch (result) {
    case 0:  return L"成功";
    case 1:  return L"ASUS 灯控服务尚未就绪";
    case 2:  return L"ASUS SDK 实例创建失败";
    case 3:  return L"请求参数无效";
    case 4:  return L"ASUS 灯控服务发生异常";
    case 5:  return L"ASUS SDK 尚未初始化";
    case 6:  return L"没有找到 Aura 灯光设备";
    case 13: return L"Aura 已被其他类别的程序占用";
    case 15: return L"当前控制会话不是 SDK 类型";
    default: return L"未知的 ASUS 灯控错误";
    }
}

static void ShowAuraError(BOOL quiet, LPCWSTR context, int result)
{
    WCHAR message[700];
    if (quiet) {
        return;
    }
    StringCchPrintfW(message,
                     sizeof(message) / sizeof(message[0]),
                     L"%s\n\n%s（Aura 返回码 %d）。",
                     context,
                     AuraResultDescription(result),
                     result);
    ShowText(FALSE, MB_ICONERROR, message);
}

static void HttpResponseInit(HttpResponse *response)
{
    ZeroMemory(response, sizeof(*response));
    response->aura_result = -9999;
}

static void HttpResponseFree(HttpResponse *response)
{
    if (response->body != NULL) {
        HeapFree(GetProcessHeap(), 0, response->body);
    }
    HttpResponseInit(response);
}

static int ParseAuraResult(const char *json)
{
    const char *cursor;
    char *end;
    long value;

    if (json == NULL) {
        return -9999;
    }

    cursor = strstr(json, "\"result\"");
    if (cursor == NULL) {
        return -9999;
    }
    cursor = strchr(cursor, ':');
    if (cursor == NULL) {
        return -9999;
    }
    ++cursor;
    while (*cursor == ' ' || *cursor == '\t' || *cursor == '\r' ||
           *cursor == '\n' || *cursor == '\"') {
        ++cursor;
    }

    value = strtol(cursor, &end, 10);
    if (end == cursor) {
        return -9999;
    }
    return (int)value;
}

static BOOL AuraClientOpenWithTimeouts(AuraClient *client,
                                       DWORD *last_error,
                                       int resolve_timeout,
                                       int connect_timeout,
                                       int send_timeout,
                                       int receive_timeout)
{
    ZeroMemory(client, sizeof(*client));

    client->session = WinHttpOpen(
        L"TufLight/2.1",
        WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (client->session == NULL) {
        *last_error = GetLastError();
        return FALSE;
    }

    if (!WinHttpSetTimeouts(
            client->session,
            resolve_timeout,
            connect_timeout,
            send_timeout,
            receive_timeout)) {
        *last_error = GetLastError();
        WinHttpCloseHandle(client->session);
        client->session = NULL;
        return FALSE;
    }

    client->connection = WinHttpConnect(
        client->session,
        SERVER_NAME,
        SERVER_PORT,
        0);
    if (client->connection == NULL) {
        *last_error = GetLastError();
        WinHttpCloseHandle(client->session);
        client->session = NULL;
        return FALSE;
    }
    return TRUE;
}

static BOOL AuraClientOpen(AuraClient *client, DWORD *last_error)
{
    return AuraClientOpenWithTimeouts(
        client,
        last_error,
        1000,
        1000,
        5000,
        20000);
}

static void AuraClientClose(AuraClient *client)
{
    if (client->connection != NULL) {
        WinHttpCloseHandle(client->connection);
    }
    if (client->session != NULL) {
        WinHttpCloseHandle(client->session);
    }
    ZeroMemory(client, sizeof(*client));
}

static BOOL AuraRequest(AuraClient *client,
                        LPCWSTR method,
                        LPCWSTR path,
                        const char *json_body,
                        HttpResponse *response,
                        DWORD *last_error)
{
    static const WCHAR JSON_HEADERS[] =
        L"Content-Type: application/json\r\nAccept: application/json\r\n";
    HINTERNET request;
    DWORD body_size;
    DWORD available;
    DWORD bytes_read;
    DWORD status_size;
    DWORD capacity;
    char *buffer;
    BOOL ok;

    HttpResponseInit(response);
    *last_error = ERROR_SUCCESS;
    request = WinHttpOpenRequest(
        client->connection,
        method,
        path,
        NULL,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_BYPASS_PROXY_CACHE);
    if (request == NULL) {
        *last_error = GetLastError();
        return FALSE;
    }

    body_size = json_body != NULL ? (DWORD)strlen(json_body) : 0;
    ok = WinHttpSendRequest(
        request,
        JSON_HEADERS,
        (DWORD)-1L,
        json_body != NULL ? (LPVOID)json_body : WINHTTP_NO_REQUEST_DATA,
        body_size,
        body_size,
        0);
    if (!ok) {
        *last_error = GetLastError();
        WinHttpCloseHandle(request);
        return FALSE;
    }

    if (!WinHttpReceiveResponse(request, NULL)) {
        *last_error = GetLastError();
        WinHttpCloseHandle(request);
        return FALSE;
    }

    status_size = sizeof(response->status_code);
    if (!WinHttpQueryHeaders(
            request,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &response->status_code,
            &status_size,
            WINHTTP_NO_HEADER_INDEX)) {
        *last_error = GetLastError();
        WinHttpCloseHandle(request);
        return FALSE;
    }

    capacity = 4096;
    buffer = (char *)HeapAlloc(GetProcessHeap(), 0, capacity);
    if (buffer == NULL) {
        *last_error = ERROR_NOT_ENOUGH_MEMORY;
        WinHttpCloseHandle(request);
        return FALSE;
    }

    response->body = buffer;
    response->body_length = 0;
    for (;;) {
        available = 0;
        if (!WinHttpQueryDataAvailable(request, &available)) {
            *last_error = GetLastError();
            HttpResponseFree(response);
            WinHttpCloseHandle(request);
            return FALSE;
        }
        if (available == 0) {
            break;
        }
        if (response->body_length >= MAX_RESPONSE_BYTES ||
            available > MAX_RESPONSE_BYTES - response->body_length - 1) {
            *last_error = ERROR_INSUFFICIENT_BUFFER;
            HttpResponseFree(response);
            WinHttpCloseHandle(request);
            return FALSE;
        }
        if (response->body_length + available + 1 > capacity) {
            DWORD new_capacity = capacity;
            char *new_buffer;
            while (new_capacity < response->body_length + available + 1) {
                new_capacity *= 2;
            }
            new_buffer = (char *)HeapReAlloc(
                GetProcessHeap(), 0, response->body, new_capacity);
            if (new_buffer == NULL) {
                *last_error = ERROR_NOT_ENOUGH_MEMORY;
                HttpResponseFree(response);
                WinHttpCloseHandle(request);
                return FALSE;
            }
            response->body = new_buffer;
            capacity = new_capacity;
        }

        bytes_read = 0;
        if (!WinHttpReadData(
                request,
                response->body + response->body_length,
                available,
                &bytes_read)) {
            *last_error = GetLastError();
            HttpResponseFree(response);
            WinHttpCloseHandle(request);
            return FALSE;
        }
        if (bytes_read == 0) {
            break;
        }
        response->body_length += bytes_read;
    }

    response->body[response->body_length] = '\0';
    response->aura_result = ParseAuraResult(response->body);
    WinHttpCloseHandle(request);

    if (response->status_code < 200 || response->status_code >= 300) {
        *last_error = ERROR_BAD_NET_RESP;
        return FALSE;
    }
    if (response->aura_result == -9999) {
        *last_error = ERROR_INVALID_DATA;
        return FALSE;
    }
    return TRUE;
}

static BOOL BuildMarkerPath(WCHAR *path, size_t path_count)
{
    WCHAR local_app_data[MAX_PATH];
    WCHAR directory[MAX_PATH];
    HRESULT hr;

    hr = SHGetFolderPathW(
        NULL,
        CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE,
        NULL,
        SHGFP_TYPE_CURRENT,
        local_app_data);
    if (FAILED(hr)) {
        SetLastError((DWORD)hr);
        return FALSE;
    }
    if (FAILED(StringCchPrintfW(
            directory,
            sizeof(directory) / sizeof(directory[0]),
            L"%s\\TufLight",
            local_app_data))) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    if (!CreateDirectoryW(directory, NULL) &&
        GetLastError() != ERROR_ALREADY_EXISTS) {
        return FALSE;
    }
    if (FAILED(StringCchPrintfW(
            path,
            path_count,
            L"%s\\off.state",
            directory))) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    return TRUE;
}

static enum GameSdkAvailability QueryGameSdkAvailability(
    DWORD *last_error,
    DWORD *process_id)
{
    SC_HANDLE manager = NULL;
    SC_HANDLE service = NULL;
    SERVICE_STATUS_PROCESS status;
    DWORD bytes_needed;
    enum GameSdkAvailability availability = GAME_SDK_QUERY_ERROR;

    *last_error = ERROR_SUCCESS;
    if (process_id != NULL) {
        *process_id = 0;
    }

    manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (manager == NULL) {
        *last_error = GetLastError();
        return GAME_SDK_QUERY_ERROR;
    }
    service = OpenServiceW(manager, GAME_SDK_SERVICE_NAME, SERVICE_QUERY_STATUS);
    if (service == NULL) {
        *last_error = GetLastError();
        availability = *last_error == ERROR_SERVICE_DOES_NOT_EXIST
            ? GAME_SDK_MISSING
            : GAME_SDK_QUERY_ERROR;
        CloseServiceHandle(manager);
        return availability;
    }

    ZeroMemory(&status, sizeof(status));
    if (!QueryServiceStatusEx(
            service,
            SC_STATUS_PROCESS_INFO,
            (LPBYTE)&status,
            sizeof(status),
            &bytes_needed)) {
        *last_error = GetLastError();
        availability = GAME_SDK_QUERY_ERROR;
    } else if (status.dwCurrentState == SERVICE_RUNNING &&
               status.dwProcessId != 0) {
        if (process_id != NULL) {
            *process_id = status.dwProcessId;
        }
        availability = GAME_SDK_RUNNING;
    } else if (status.dwCurrentState == SERVICE_START_PENDING ||
               status.dwCurrentState == SERVICE_CONTINUE_PENDING) {
        availability = GAME_SDK_STARTING;
    } else {
        availability = GAME_SDK_STOPPED;
    }

    CloseServiceHandle(service);
    CloseServiceHandle(manager);
    return availability;
}

static BOOL QueryProcessStartTime(DWORD process_id,
                                  ULONGLONG *process_started,
                                  DWORD *last_error)
{
    typedef struct LocalUnicodeString {
        USHORT length;
        USHORT maximum_length;
        PWSTR buffer;
    } LocalUnicodeString;
    typedef struct SystemProcessInformationPrefix {
        ULONG next_entry_offset;
        ULONG number_of_threads;
        LARGE_INTEGER working_set_private_size;
        ULONG hard_fault_count;
        ULONG number_of_threads_high_watermark;
        ULONGLONG cycle_time;
        LARGE_INTEGER create_time;
        LARGE_INTEGER user_time;
        LARGE_INTEGER kernel_time;
        LocalUnicodeString image_name;
        LONG base_priority;
        HANDLE unique_process_id;
    } SystemProcessInformationPrefix;
    typedef LONG (NTAPI *NtQuerySystemInformationFunction)(
        ULONG,
        PVOID,
        ULONG,
        PULONG);
    const ULONG system_process_information = 5;
    const LONG status_info_length_mismatch = (LONG)0xC0000004L;
    HMODULE ntdll;
    FARPROC raw_query;
    NtQuerySystemInformationFunction query_system_information = NULL;
    BYTE *buffer = NULL;
    ULONG buffer_size = 0;
    ULONG required_size = 0;
    LONG status;
    int attempt;

    *process_started = 0;
    *last_error = ERROR_SUCCESS;
    ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll == NULL) {
        *last_error = GetLastError();
        return FALSE;
    }
    raw_query = GetProcAddress(ntdll, "NtQuerySystemInformation");
    if (raw_query == NULL || sizeof(raw_query) != sizeof(query_system_information)) {
        *last_error = ERROR_PROC_NOT_FOUND;
        return FALSE;
    }
    memcpy(&query_system_information, &raw_query, sizeof(query_system_information));

    status = query_system_information(
        system_process_information,
        NULL,
        0,
        &required_size);
    (void)status;
    buffer_size = required_size > 0 && required_size < MAXDWORD - 65536UL
        ? required_size + 65536UL
        : 1024UL * 1024UL;

    for (attempt = 0; attempt < 3; ++attempt) {
        BYTE *cursor;
        ULONG remaining;

        buffer = (BYTE *)HeapAlloc(GetProcessHeap(), 0, buffer_size);
        if (buffer == NULL) {
            *last_error = ERROR_NOT_ENOUGH_MEMORY;
            return FALSE;
        }
        required_size = 0;
        status = query_system_information(
            system_process_information,
            buffer,
            buffer_size,
            &required_size);
        if (status == status_info_length_mismatch) {
            HeapFree(GetProcessHeap(), 0, buffer);
            buffer = NULL;
            if (required_size == 0 || required_size >= MAXDWORD - 65536UL) {
                *last_error = ERROR_INSUFFICIENT_BUFFER;
                return FALSE;
            }
            buffer_size = required_size + 65536UL;
            continue;
        }
        if (status < 0) {
            HeapFree(GetProcessHeap(), 0, buffer);
            *last_error = ERROR_GEN_FAILURE;
            return FALSE;
        }

        cursor = buffer;
        remaining = buffer_size;
        while (remaining >= sizeof(SystemProcessInformationPrefix)) {
            SystemProcessInformationPrefix *entry =
                (SystemProcessInformationPrefix *)cursor;
            if ((DWORD)(ULONG_PTR)entry->unique_process_id == process_id) {
                if (entry->create_time.QuadPart <= 0) {
                    HeapFree(GetProcessHeap(), 0, buffer);
                    *last_error = ERROR_INVALID_DATA;
                    return FALSE;
                }
                *process_started = (ULONGLONG)entry->create_time.QuadPart;
                HeapFree(GetProcessHeap(), 0, buffer);
                return TRUE;
            }
            if (entry->next_entry_offset == 0) {
                break;
            }
            if (entry->next_entry_offset <
                    sizeof(SystemProcessInformationPrefix) ||
                entry->next_entry_offset > remaining) {
                HeapFree(GetProcessHeap(), 0, buffer);
                *last_error = ERROR_INVALID_DATA;
                return FALSE;
            }
            cursor += entry->next_entry_offset;
            remaining -= entry->next_entry_offset;
        }
        HeapFree(GetProcessHeap(), 0, buffer);
        *last_error = ERROR_NOT_FOUND;
        return FALSE;
    }

    *last_error = ERROR_INSUFFICIENT_BUFFER;
    return FALSE;
}

static BOOL GetGameSdkIdentity(ServiceIdentity *identity, DWORD *last_error)
{
    SC_HANDLE manager = NULL;
    SC_HANDLE service = NULL;
    SERVICE_STATUS_PROCESS status;
    DWORD bytes_needed;
    BOOL success = FALSE;

    ZeroMemory(identity, sizeof(*identity));
    *last_error = ERROR_SUCCESS;

    manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (manager == NULL) {
        *last_error = GetLastError();
        goto cleanup;
    }
    service = OpenServiceW(manager, GAME_SDK_SERVICE_NAME, SERVICE_QUERY_STATUS);
    if (service == NULL) {
        *last_error = GetLastError();
        goto cleanup;
    }
    if (!QueryServiceStatusEx(
            service,
            SC_STATUS_PROCESS_INFO,
            (LPBYTE)&status,
            sizeof(status),
            &bytes_needed)) {
        *last_error = GetLastError();
        goto cleanup;
    }
    if (status.dwCurrentState != SERVICE_RUNNING ||
        status.dwProcessId == 0) {
        *last_error = ERROR_SERVICE_NOT_ACTIVE;
        goto cleanup;
    }

    identity->process_id = status.dwProcessId;
    if (!QueryProcessStartTime(
            status.dwProcessId,
            &identity->process_started,
            last_error)) {
        goto cleanup;
    }
    success = TRUE;

cleanup:
    if (service != NULL) {
        CloseServiceHandle(service);
    }
    if (manager != NULL) {
        CloseServiceHandle(manager);
    }
    return success;
}

static BOOL ParseUnsignedField(const char *text,
                               const char *field,
                               ULONGLONG *value)
{
    const char *cursor = strstr(text, field);
    ULONGLONG parsed = 0;
    BOOL has_digit = FALSE;

    if (cursor == NULL) {
        return FALSE;
    }
    cursor += strlen(field);
    while (*cursor >= '0' && *cursor <= '9') {
        ULONGLONG digit = (ULONGLONG)(*cursor - '0');
        if (parsed > (((ULONGLONG)-1) - digit) / 10) {
            return FALSE;
        }
        parsed = parsed * 10 + digit;
        has_digit = TRUE;
        ++cursor;
    }
    if (!has_digit ||
        (*cursor != '\r' && *cursor != '\n' && *cursor != '\0')) {
        return FALSE;
    }
    *value = parsed;
    return TRUE;
}

static enum MarkerState ReadMarkerState(LPCWSTR path)
{
    HANDLE file;
    char contents[512];
    DWORD bytes_read;
    ULONGLONG version;
    ULONGLONG process_id;
    ULONGLONG process_started;
    ServiceIdentity current;
    DWORD ignored_error;
    BOOL is_off;
    BOOL is_acquiring;
    BOOL is_pending;
    BOOL is_released;

    file = CreateFileW(
        path,
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND
            ? MARKER_NONE
            : MARKER_UNTRUSTED;
    }
    if (!ReadFile(
            file,
            contents,
            (DWORD)(sizeof(contents) - 1),
            &bytes_read,
            NULL)) {
        CloseHandle(file);
        return MARKER_UNTRUSTED;
    }
    CloseHandle(file);
    contents[bytes_read] = '\0';

    if (!ParseUnsignedField(contents, "version=", &version) || version != 3 ||
        !ParseUnsignedField(contents, "pid=", &process_id) ||
        process_id == 0 || process_id > MAXDWORD ||
        !ParseUnsignedField(contents, "started=", &process_started)) {
        return MARKER_UNTRUSTED;
    }

    is_off = strstr(contents, "state=off\r\n") != NULL ||
             strstr(contents, "state=off\n") != NULL;
    is_acquiring = strstr(contents, "state=acquiring\r\n") != NULL ||
                   strstr(contents, "state=acquiring\n") != NULL;
    is_pending = strstr(contents, "state=acquired\r\n") != NULL ||
                 strstr(contents, "state=acquired\n") != NULL ||
                 strstr(contents, "state=releasing\r\n") != NULL ||
                 strstr(contents, "state=releasing\n") != NULL;
    is_released = strstr(contents, "state=released\r\n") != NULL ||
                  strstr(contents, "state=released\n") != NULL;
    if (is_released) {
        return MARKER_NONE;
    }
    if (!is_off && !is_acquiring && !is_pending) {
        return MARKER_UNTRUSTED;
    }

    if (!GetGameSdkIdentity(&current, &ignored_error) ||
        current.process_id != (DWORD)process_id ||
        current.process_started != process_started) {
        return MARKER_UNTRUSTED;
    }
    if (is_off) {
        return MARKER_OWNED_OFF;
    }
    return is_acquiring ? MARKER_AMBIGUOUS : MARKER_OWNED_PENDING;
}

static BOOL WriteMarker(LPCWSTR path,
                        LPCSTR state,
                        const ServiceIdentity *identity)
{
    WCHAR temporary_path[MAX_PATH];
    char contents[256];
    HRESULT format_result;
    HANDLE file;
    DWORD length;
    DWORD written;
    DWORD error;

    format_result = StringCchPrintfW(
        temporary_path,
        sizeof(temporary_path) / sizeof(temporary_path[0]),
        L"%s.tmp",
        path);
    if (FAILED(format_result)) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    format_result = StringCchPrintfA(
        contents,
        sizeof(contents) / sizeof(contents[0]),
        "version=3\r\nbackend=ASUS GameSDK REST\r\npid=%lu\r\n"
        "started=%I64u\r\nstate=%s\r\n",
        identity->process_id,
        identity->process_started,
        state);
    if (FAILED(format_result)) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    file = CreateFileW(
        temporary_path,
        GENERIC_WRITE,
        0,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    length = (DWORD)strlen(contents);
    if (!WriteFile(file, contents, length, &written, NULL) ||
        written != length ||
        !FlushFileBuffers(file)) {
        error = GetLastError();
        if (error == ERROR_SUCCESS) {
            error = ERROR_WRITE_FAULT;
        }
        CloseHandle(file);
        DeleteFileW(temporary_path);
        SetLastError(error);
        return FALSE;
    }
    CloseHandle(file);

    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    if (!MoveFileExW(
            temporary_path,
            path,
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = GetLastError();
        DeleteFileW(temporary_path);
        SetLastError(error);
        return FALSE;
    }
    SetFileAttributesW(path, FILE_ATTRIBUTE_HIDDEN);
    return TRUE;
}

static BOOL DeleteMarker(LPCWSTR path)
{
    if (DeleteFileW(path) || GetLastError() == ERROR_FILE_NOT_FOUND) {
        return TRUE;
    }
    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    return DeleteFileW(path) || GetLastError() == ERROR_FILE_NOT_FOUND;
}

static BOOL MarkerFileExists(LPCWSTR path)
{
    DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static BOOL InvalidateAndDeleteMarker(LPCWSTR path)
{
    ServiceIdentity identity;
    DWORD ignored_error;
    BOOL invalidated = FALSE;
    BOOL deleted;

    if (GetGameSdkIdentity(&identity, &ignored_error)) {
        invalidated = WriteMarker(path, "released", &identity);
    }
    deleted = DeleteMarker(path);
    return invalidated || deleted;
}

static BOOL JsonHasKey(const char *json, const char *key)
{
    char token[96];
    if (json == NULL || key == NULL) {
        return FALSE;
    }
    if (FAILED(StringCchPrintfA(
            token,
            sizeof(token) / sizeof(token[0]),
            "\"%s\"",
            key))) {
        return FALSE;
    }
    return strstr(json, token) != NULL;
}

static BOOL AppendAscii(char *destination,
                        size_t capacity,
                        size_t *length,
                        const char *source)
{
    size_t source_length = strlen(source);
    if (*length + source_length + 1 > capacity) {
        return FALSE;
    }
    CopyMemory(destination + *length, source, source_length);
    *length += source_length;
    destination[*length] = '\0';
    return TRUE;
}

static BOOL BuildOffPayload(const char *device_json,
                            char *payload,
                            size_t capacity,
                            DWORD *matched_devices)
{
    size_t length = 0;
    size_t index;

    *matched_devices = 0;
    payload[0] = '\0';
    if (!AppendAscii(payload, capacity, &length, "{\"data\":[")) {
        return FALSE;
    }

    /* Use the documented direct-apply form: one entry per device. */
    for (index = 0; index < HOST_DEVICE_COUNT; ++index) {
        if (!JsonHasKey(device_json, HOST_DEVICE_NAMES[index])) {
            continue;
        }
        if (*matched_devices != 0 &&
            !AppendAscii(payload, capacity, &length, ",")) {
            return FALSE;
        }
        if (!AppendAscii(payload, capacity, &length, "{\"device\":\"") ||
            !AppendAscii(payload, capacity, &length, HOST_DEVICE_NAMES[index]) ||
            !AppendAscii(payload, capacity, &length,
                         "\",\"range\":\"all\",\"color\":\"0\","
                         "\"apply\":\"true\"}")) {
            return FALSE;
        }
        ++(*matched_devices);
    }

    return AppendAscii(payload, capacity, &length, "]}");
}

static BOOL QueryAuraState(AuraClient *client,
                           int *aura_result,
                           HttpResponse *response,
                           DWORD *last_error)
{
    if (!AuraRequest(
            client,
            L"GET",
            API_DEVICES,
            NULL,
            response,
            last_error)) {
        return FALSE;
    }
    *aura_result = response->aura_result;
    return TRUE;
}

static BOOL ReleaseAuraSession(AuraClient *client,
                               DWORD *last_error,
                               int *aura_result)
{
    HttpResponse response;
    HttpResponse probe;
    DWORD delete_error = ERROR_SUCCESS;
    DWORD probe_error = ERROR_SUCCESS;
    int state = -9999;
    BOOL delete_ok;

    *last_error = ERROR_SUCCESS;
    *aura_result = -9999;
    delete_ok = AuraRequest(
        client,
        L"DELETE",
        API_ROOT,
        NULL,
        &response,
        &delete_error);
    if (delete_ok) {
        *aura_result = response.aura_result;
        if (response.aura_result == 0 || response.aura_result == 5) {
            HttpResponseFree(&response);
            return TRUE;
        }
    }
    HttpResponseFree(&response);

    if (QueryAuraState(client, &state, &probe, &probe_error)) {
        HttpResponseFree(&probe);
        if (state == 5) {
            *aura_result = state;
            return TRUE;
        }
        if (*aura_result == -9999) {
            *aura_result = state;
        }
    } else {
        HttpResponseFree(&probe);
    }

    *last_error = delete_error != ERROR_SUCCESS ? delete_error : probe_error;
    return FALSE;
}

static BOOL RollBackOwnedSession(AuraClient *client, LPCWSTR marker_path)
{
    DWORD ignored_error;
    int ignored_result;
    if (!ReleaseAuraSession(client, &ignored_error, &ignored_result)) {
        return FALSE;
    }
    return InvalidateAndDeleteMarker(marker_path);
}

static int TurnOn(AuraClient *client,
                  LPCWSTR marker_path,
                  BOOL force_release,
                  BOOL quiet)
{
    HttpResponse response;
    DWORD error;
    int release_result;
    int state;
    ServiceIdentity identity;
    enum MarkerState marker_state = ReadMarkerState(marker_path);
    BOOL marker_owned = marker_state == MARKER_OWNED_OFF ||
                        marker_state == MARKER_OWNED_PENDING;

    if (!QueryAuraState(client, &state, &response, &error)) {
        ShowWin32Error(quiet, L"无法读取当前灯光状态。", error);
        HttpResponseFree(&response);
        return EXIT_ERROR;
    }
    HttpResponseFree(&response);

    if (state == 5) {
        if (MarkerFileExists(marker_path) &&
            !InvalidateAndDeleteMarker(marker_path)) {
            error = GetLastError();
            ShowWin32Error(quiet, L"Aura 已开启，但无法失效旧状态标记。", error);
            return EXIT_ERROR;
        }
        return EXIT_OK;
    }
    if (state != 0) {
        ShowAuraError(quiet, L"无法读取当前灯光状态。", state);
        return EXIT_ERROR;
    }
    if (!marker_owned && !force_release) {
        ShowText(
            quiet,
            MB_ICONWARNING,
            L"Aura 当前由另一个程序控制。\n\n"
            L"为避免中断游戏或其他灯效程序，本工具没有强制抢占。"
            L"如确定要归还控制，请运行 TufLight.exe --release。");
        return EXIT_STATUS_EXTERNAL;
    }

    if (marker_owned) {
        if (!GetGameSdkIdentity(&identity, &error) ||
            !WriteMarker(marker_path, "releasing", &identity)) {
            if (error == ERROR_SUCCESS) {
                error = GetLastError();
            }
            ShowWin32Error(quiet, L"无法安全记录 Aura 释放事务。", error);
            return EXIT_ERROR;
        }
    }

    if (!ReleaseAuraSession(client, &error, &release_result)) {
        if (error != ERROR_SUCCESS) {
            ShowWin32Error(quiet, L"无法确认 Aura 已恢复默认灯效；已保留恢复标记。", error);
        } else {
            ShowAuraError(quiet, L"无法确认 Aura 已恢复默认灯效；已保留恢复标记。", release_result);
        }
        return EXIT_ERROR;
    }

    if (!InvalidateAndDeleteMarker(marker_path)) {
        error = GetLastError();
        ShowWin32Error(quiet, L"Aura 已恢复，但无法安全清除本工具的状态标记。", error);
        return EXIT_ERROR;
    }
    return EXIT_OK;
}

static int TurnOff(AuraClient *client, LPCWSTR marker_path, BOOL quiet)
{
    static const char ACQUIRE_BODY[] = "{\"category\":\"SDK\"}";
    char off_payload[4096];
    HttpResponse response;
    HttpResponse devices;
    DWORD error;
    DWORD matched_devices;
    int state;
    enum MarkerState marker_state;
    ServiceIdentity identity;

    HttpResponseInit(&devices);
    marker_state = ReadMarkerState(marker_path);

    if (!QueryAuraState(client, &state, &response, &error)) {
        ShowWin32Error(quiet, L"无法连接 ASUS 本地灯控服务。", error);
        HttpResponseFree(&response);
        return EXIT_ERROR;
    }

    if (state == 0) {
        if (marker_state == MARKER_OWNED_OFF ||
            marker_state == MARKER_OWNED_PENDING) {
            devices = response;
            HttpResponseInit(&response);
            goto apply_black;
        }
        HttpResponseFree(&response);
        ShowText(
            quiet,
            MB_ICONWARNING,
            L"Aura 当前由另一个程序控制。\n\n"
            L"为避免破坏正在运行的游戏灯效，本工具没有抢占它。"
            L"请先退出其他灯控程序后重试。");
        return EXIT_STATUS_EXTERNAL;
    }
    HttpResponseFree(&response);
    if (state != 5) {
        ShowAuraError(quiet, L"ASUS 灯控服务当前不可用。", state);
        return EXIT_ERROR;
    }

    DeleteMarker(marker_path);
    if (!GetGameSdkIdentity(&identity, &error)) {
        ShowWin32Error(quiet, L"无法验证 ASUS GameSDK Service 身份。", error);
        return EXIT_ERROR;
    }
    if (!WriteMarker(marker_path, "acquiring", &identity)) {
        error = GetLastError();
        ShowWin32Error(quiet, L"无法创建原子灯光状态标记。", error);
        return EXIT_ERROR;
    }

    if (!AuraRequest(
            client,
            L"POST",
            API_ROOT,
            ACQUIRE_BODY,
            &response,
            &error)) {
        ShowWin32Error(
            quiet,
            L"Aura 接管请求的结果不确定。为避免误关其他程序的会话，"
            L"已保留恢复标记；请在窗口中确认归还控制，"
            L"或用 --release 明确归还控制。",
            error);
        HttpResponseFree(&response);
        return EXIT_ERROR;
    }
    state = response.aura_result;
    HttpResponseFree(&response);
    if (state != 0) {
        InvalidateAndDeleteMarker(marker_path);
        ShowAuraError(quiet, L"无法取得 Aura 灯光控制权。", state);
        return EXIT_ERROR;
    }

    if (!GetGameSdkIdentity(&identity, &error) ||
        !WriteMarker(marker_path, "acquired", &identity)) {
        if (error == ERROR_SUCCESS) {
            error = GetLastError();
        }
        RollBackOwnedSession(client, marker_path);
        ShowWin32Error(quiet, L"取得控制权后无法确认 ASUS 服务身份。", error);
        return EXIT_ERROR;
    }

    if (!QueryAuraState(client, &state, &devices, &error)) {
        RollBackOwnedSession(client, marker_path);
        ShowWin32Error(quiet, L"取得控制权后无法枚举灯光设备。", error);
        HttpResponseFree(&devices);
        return EXIT_ERROR;
    }
    if (state != 0) {
        RollBackOwnedSession(client, marker_path);
        ShowAuraError(quiet, L"取得控制权后没有找到灯光设备。", state);
        HttpResponseFree(&devices);
        return EXIT_ERROR;
    }

apply_black:
    if (!BuildOffPayload(
            devices.body,
            off_payload,
            sizeof(off_payload),
            &matched_devices) ||
        matched_devices == 0) {
        RollBackOwnedSession(client, marker_path);
        ShowText(
            quiet,
            MB_ICONERROR,
            L"Aura 已连接，但没有识别到主板、显卡、内存或机箱灯光设备。");
        HttpResponseFree(&devices);
        return EXIT_ERROR;
    }

    if (!AuraRequest(
            client,
            L"PUT",
            API_DEVICES,
            off_payload,
            &response,
            &error)) {
        RollBackOwnedSession(client, marker_path);
        ShowWin32Error(quiet, L"向 Aura 写入全黑灯效失败。", error);
        HttpResponseFree(&response);
        HttpResponseFree(&devices);
        return EXIT_ERROR;
    }
    state = response.aura_result;
    HttpResponseFree(&response);
    if (state != 0) {
        RollBackOwnedSession(client, marker_path);
        ShowAuraError(quiet, L"向 Aura 写入全黑灯效失败。", state);
        HttpResponseFree(&devices);
        return EXIT_ERROR;
    }

    error = ERROR_SUCCESS;
    if (!GetGameSdkIdentity(&identity, &error) ||
        !WriteMarker(marker_path, "off", &identity)) {
        if (error == ERROR_SUCCESS) {
            error = GetLastError();
        }
        RollBackOwnedSession(client, marker_path);
        ShowWin32Error(
            quiet,
            L"灯光已关闭，但无法确认状态；已请求恢复并保留必要的恢复标记。",
            error);
        HttpResponseFree(&devices);
        return EXIT_ERROR;
    }

    HttpResponseFree(&devices);
    return EXIT_OK;
}

static int ShowStatus(AuraClient *client, LPCWSTR marker_path, BOOL quiet)
{
    HttpResponse response;
    DWORD error;
    int state;
    enum MarkerState marker_state = ReadMarkerState(marker_path);

    if (!QueryAuraState(client, &state, &response, &error)) {
        ShowWin32Error(quiet, L"无法读取当前灯光状态。", error);
        HttpResponseFree(&response);
        return EXIT_ERROR;
    }
    HttpResponseFree(&response);

    if (state == 0 && marker_state == MARKER_OWNED_OFF) {
        ShowText(quiet, MB_ICONINFORMATION, L"主机 Aura 灯光：已关闭");
        return EXIT_STATUS_OFF;
    }
    if (state == 5) {
        if (MarkerFileExists(marker_path) &&
            !InvalidateAndDeleteMarker(marker_path)) {
            error = GetLastError();
            ShowWin32Error(quiet, L"Aura 已开启，但无法失效旧状态标记。", error);
            return EXIT_ERROR;
        }
        ShowText(quiet, MB_ICONINFORMATION, L"主机 Aura 灯光：已开启（Aura 默认灯效）");
        return EXIT_STATUS_ON;
    }
    if (state == 0 && marker_state == MARKER_OWNED_PENDING) {
        ShowText(
            quiet,
            MB_ICONWARNING,
            L"上一次关灯操作未完整结束。请再次运行“关灯”以自动修复。");
        return EXIT_ERROR;
    }
    if (state == 0) {
        ShowText(quiet, MB_ICONWARNING, L"Aura 正由另一个灯效程序控制。");
        return EXIT_STATUS_EXTERNAL;
    }

    ShowAuraError(quiet, L"无法读取当前灯光状态。", state);
    return EXIT_ERROR;
}

static int ScaleForDpi(UINT dpi, int logical_value)
{
    return MulDiv(logical_value, (int)dpi, 96);
}

static UINT QueryWindowDpi(HWND window)
{
    HDC dc = GetDC(window);
    int dpi = 96;
    if (dc != NULL) {
        int queried = GetDeviceCaps(dc, LOGPIXELSX);
        if (queried > 0) {
            dpi = queried;
        }
        ReleaseDC(window, dc);
    }
    return (UINT)dpi;
}

static void DeleteGuiFonts(GuiWindowState *state)
{
    if (state->title_font != NULL) {
        DeleteObject(state->title_font);
        state->title_font = NULL;
    }
    if (state->body_font != NULL) {
        DeleteObject(state->body_font);
        state->body_font = NULL;
    }
    if (state->detail_font != NULL) {
        DeleteObject(state->detail_font);
        state->detail_font = NULL;
    }
}

static HFONT CreateGuiFont(UINT dpi, int logical_size, LONG weight)
{
    LOGFONTW font;
    ZeroMemory(&font, sizeof(font));
    font.lfHeight = -ScaleForDpi(dpi, logical_size);
    font.lfWeight = weight;
    font.lfQuality = CLEARTYPE_QUALITY;
    StringCchCopyW(
        font.lfFaceName,
        sizeof(font.lfFaceName) / sizeof(font.lfFaceName[0]),
        L"Segoe UI");
    return CreateFontIndirectW(&font);
}

static void RecreateGuiFonts(GuiWindowState *state)
{
    DeleteGuiFonts(state);
    state->title_font = CreateGuiFont(state->dpi, 25, FW_SEMIBOLD);
    state->body_font = CreateGuiFont(state->dpi, 15, FW_SEMIBOLD);
    state->detail_font = CreateGuiFont(state->dpi, 12, FW_NORMAL);
}

static HGDIOBJ SelectAvailableFont(HDC dc, HFONT font)
{
    HGDIOBJ selected = font != NULL
        ? (HGDIOBJ)font
        : GetStockObject(DEFAULT_GUI_FONT);
    return SelectObject(dc, selected);
}

static void FillSolidRect(HDC dc, const RECT *rectangle, COLORREF color)
{
    HBRUSH brush = CreateSolidBrush(color);
    if (brush != NULL) {
        FillRect(dc, rectangle, brush);
        DeleteObject(brush);
    }
}

static void FillRoundedRect(HDC dc,
                            const RECT *rectangle,
                            int radius,
                            COLORREF color)
{
    HBRUSH brush = CreateSolidBrush(color);
    HGDIOBJ old_brush;
    HGDIOBJ old_pen;
    if (brush == NULL) {
        return;
    }
    old_brush = SelectObject(dc, brush);
    old_pen = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(
        dc,
        rectangle->left,
        rectangle->top,
        rectangle->right,
        rectangle->bottom,
        radius,
        radius);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(brush);
}

static void LayoutGuiChildren(HWND window, GuiWindowState *state)
{
    RECT client;
    int switch_width = ScaleForDpi(state->dpi, 56);
    int switch_height = ScaleForDpi(state->dpi, 34);
    int right_margin = ScaleForDpi(state->dpi, 28);
    int action_width = ScaleForDpi(state->dpi, 188);
    int action_height = ScaleForDpi(state->dpi, 34);

    GetClientRect(window, &client);
    MoveWindow(
        state->host_switch,
        client.right - right_margin - switch_width,
        ScaleForDpi(state->dpi, 105),
        switch_width,
        switch_height,
        TRUE);
    MoveWindow(
        state->action_button,
        ScaleForDpi(state->dpi, 22),
        ScaleForDpi(state->dpi, 214),
        action_width,
        action_height,
        TRUE);
}

static enum GuiDisplayState ProbeGuiState(DWORD *last_error)
{
    enum GameSdkAvailability service_state;
    enum MarkerState marker_state;
    WCHAR marker_path[MAX_PATH];
    AuraClient client;
    HttpResponse response;
    DWORD ignored_process_id;
    DWORD request_error = ERROR_SUCCESS;
    int aura_state;

    *last_error = ERROR_SUCCESS;
    service_state = QueryGameSdkAvailability(last_error, &ignored_process_id);
    switch (service_state) {
    case GAME_SDK_MISSING:
        return GUI_STATE_SERVICE_MISSING;
    case GAME_SDK_STOPPED:
        return GUI_STATE_SERVICE_STOPPED;
    case GAME_SDK_STARTING:
        return GUI_STATE_SERVICE_STARTING;
    case GAME_SDK_QUERY_ERROR:
        return GUI_STATE_ERROR;
    case GAME_SDK_RUNNING:
    default:
        break;
    }

    if (!BuildMarkerPath(
            marker_path,
            sizeof(marker_path) / sizeof(marker_path[0]))) {
        *last_error = GetLastError();
        return GUI_STATE_ERROR;
    }
    marker_state = ReadMarkerState(marker_path);

    if (!AuraClientOpenWithTimeouts(
            &client,
            &request_error,
            500,
            500,
            1000,
            3000)) {
        *last_error = request_error;
        return GUI_STATE_ENDPOINT_UNAVAILABLE;
    }
    if (!QueryAuraState(&client, &aura_state, &response, &request_error)) {
        enum GameSdkAvailability after_request;
        DWORD service_error;
        HttpResponseFree(&response);
        AuraClientClose(&client);
        after_request = QueryGameSdkAvailability(
            &service_error,
            &ignored_process_id);
        if (after_request == GAME_SDK_STOPPED) {
            *last_error = ERROR_SERVICE_NOT_ACTIVE;
            return GUI_STATE_SERVICE_STOPPED;
        }
        if (after_request == GAME_SDK_STARTING) {
            *last_error = request_error;
            return GUI_STATE_SERVICE_STARTING;
        }
        *last_error = request_error;
        return request_error == ERROR_WINHTTP_CANNOT_CONNECT ||
               request_error == ERROR_WINHTTP_TIMEOUT
            ? GUI_STATE_ENDPOINT_UNAVAILABLE
            : GUI_STATE_ERROR;
    }
    HttpResponseFree(&response);
    AuraClientClose(&client);

    if (aura_state == 5) {
        if (MarkerFileExists(marker_path) &&
            !InvalidateAndDeleteMarker(marker_path)) {
            *last_error = GetLastError();
            return GUI_STATE_ERROR;
        }
        return GUI_STATE_ON;
    }
    if (aura_state == 0 && marker_state == MARKER_OWNED_OFF) {
        return GUI_STATE_OFF;
    }
    if (aura_state == 0 && marker_state == MARKER_OWNED_PENDING) {
        return GUI_STATE_RECOVERY_NEEDED;
    }
    if (aura_state == 0 && marker_state == MARKER_AMBIGUOUS) {
        return GUI_STATE_AMBIGUOUS;
    }
    if (aura_state == 0) {
        return GUI_STATE_EXTERNAL;
    }
    if (aura_state == 1) {
        return GUI_STATE_SERVICE_STARTING;
    }
    return GUI_STATE_ERROR;
}

static BOOL IsGameSdkEndpointReady(void)
{
    AuraClient client;
    HttpResponse response;
    DWORD error;
    int aura_state;
    BOOL ready = FALSE;

    HttpResponseInit(&response);
    if (!AuraClientOpenWithTimeouts(
            &client,
            &error,
            200,
            200,
            500,
            1000)) {
        return FALSE;
    }
    if (QueryAuraState(&client, &aura_state, &response, &error)) {
        ready = aura_state == 0 || aura_state == 5;
    }
    HttpResponseFree(&response);
    AuraClientClose(&client);
    return ready;
}

static BOOL WaitForGameSdkEndpoint(void)
{
    int attempt;
    for (attempt = 0; attempt < 20; ++attempt) {
        if (IsGameSdkEndpointReady()) {
            return TRUE;
        }
        Sleep(250);
    }
    return FALSE;
}

static BOOL RunElevatedServiceRepair(HWND owner,
                                     DWORD *last_error,
                                     BOOL *cancelled)
{
    WCHAR system_directory[MAX_PATH];
    WCHAR tool_path[MAX_PATH];
    LPCWSTR tool_parameters;
    SHELLEXECUTEINFOW execution;
    DWORD wait_result;
    DWORD wait_error = ERROR_SUCCESS;
    DWORD exit_code = 1;
    DWORD service_error;
    DWORD process_id;
    enum GameSdkAvailability availability;
    int attempt;
    BOOL restart_required;
    BOOL helper_timed_out = FALSE;

    *last_error = ERROR_SUCCESS;
    *cancelled = FALSE;
    availability = QueryGameSdkAvailability(&service_error, &process_id);
    restart_required = availability == GAME_SDK_RUNNING;
    if (availability == GAME_SDK_MISSING) {
        *last_error = ERROR_SERVICE_DOES_NOT_EXIST;
        return FALSE;
    }

    if (GetSystemDirectoryW(
            system_directory,
            sizeof(system_directory) / sizeof(system_directory[0])) == 0) {
        *last_error = GetLastError();
        if (*last_error == ERROR_SUCCESS) {
            *last_error = ERROR_INSUFFICIENT_BUFFER;
        }
        return FALSE;
    }
    if (restart_required) {
        if (FAILED(StringCchPrintfW(
                tool_path,
                sizeof(tool_path) / sizeof(tool_path[0]),
                L"%s\\WindowsPowerShell\\v1.0\\powershell.exe",
                system_directory))) {
            *last_error = ERROR_INSUFFICIENT_BUFFER;
            return FALSE;
        }
        tool_parameters =
            L"-NoLogo -NoProfile -NonInteractive -WindowStyle Hidden "
            L"-Command \"$ErrorActionPreference='Stop';"
            L"$s=Get-Service -Name 'GameSDK Service';"
            L"if($s.Status -ne 'Stopped'){$s.Stop();"
            L"$s.WaitForStatus('Stopped',[TimeSpan]::FromSeconds(20))};"
            L"$s.Start();"
            L"$s.WaitForStatus('Running',[TimeSpan]::FromSeconds(20))\"";
    } else {
        if (FAILED(StringCchPrintfW(
                tool_path,
                sizeof(tool_path) / sizeof(tool_path[0]),
                L"%s\\sc.exe",
                system_directory))) {
            *last_error = ERROR_INSUFFICIENT_BUFFER;
            return FALSE;
        }
        tool_parameters = L"start \"GameSDK Service\"";
    }

    ZeroMemory(&execution, sizeof(execution));
    execution.cbSize = sizeof(execution);
    execution.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    execution.hwnd = owner;
    execution.lpVerb = L"runas";
    execution.lpFile = tool_path;
    execution.lpParameters = tool_parameters;
    execution.nShow = SW_HIDE;
    if (!ShellExecuteExW(&execution)) {
        *last_error = GetLastError();
        *cancelled = *last_error == ERROR_CANCELLED;
        return FALSE;
    }
    if (execution.hProcess == NULL) {
        *last_error = ERROR_INVALID_HANDLE;
        return FALSE;
    }

    wait_result = WaitForSingleObject(execution.hProcess, 60000);
    if (wait_result == WAIT_OBJECT_0) {
        GetExitCodeProcess(execution.hProcess, &exit_code);
    } else {
        wait_error = wait_result == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
        helper_timed_out = wait_result == WAIT_TIMEOUT;
        if (TerminateProcess(execution.hProcess, wait_error)) {
            DWORD terminated_wait = WaitForSingleObject(execution.hProcess, 5000);
            if (terminated_wait != WAIT_OBJECT_0) {
                /* Termination is asynchronous; do not release the mutex early. */
                WaitForSingleObject(execution.hProcess, INFINITE);
            }
        } else {
            /* Keep the operation mutex held until the privileged helper exits. */
            WaitForSingleObject(execution.hProcess, INFINITE);
        }
    }
    CloseHandle(execution.hProcess);
    if (wait_result != WAIT_OBJECT_0 && !helper_timed_out) {
        *last_error = wait_error;
        return FALSE;
    }

    for (attempt = 0; attempt < 50; ++attempt) {
        availability = QueryGameSdkAvailability(&service_error, &process_id);
        if (availability == GAME_SDK_RUNNING) {
            break;
        }
        Sleep(200);
    }
    if (availability == GAME_SDK_RUNNING) {
        if (WaitForGameSdkEndpoint()) {
            return TRUE;
        }
        *last_error = ERROR_WINHTTP_CANNOT_CONNECT;
        return FALSE;
    }
    *last_error = exit_code == 0
        ? ERROR_SERVICE_REQUEST_TIMEOUT
        : (helper_timed_out ? ERROR_TIMEOUT : ERROR_SERVICE_NOT_ACTIVE);
    return FALSE;
}

static DWORD WINAPI GuiWorkerThread(LPVOID parameter)
{
    GuiJobContext *context = (GuiJobContext *)parameter;
    GuiJobResult *result = (GuiJobResult *)HeapAlloc(
        GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*result));
    HANDLE operation_mutex = NULL;
    DWORD mutex_error;
    DWORD error = ERROR_SUCCESS;

    if (result == NULL) {
        if (!PostMessageW(
                context->window,
                WM_GUI_JOB_DONE,
                ERROR_NOT_ENOUGH_MEMORY,
                0)) {
            /* The window is already gone, so there is nothing left to notify. */
        }
        HeapFree(GetProcessHeap(), 0, context);
        return 0;
    }

    result->job = context->job;
    result->state = GUI_STATE_ERROR;
    result->controller_result = EXIT_ERROR;
    operation_mutex = CreateMutexW(NULL, TRUE, MUTEX_NAME);
    if (operation_mutex == NULL) {
        result->win32_error = GetLastError();
        goto complete;
    }
    mutex_error = GetLastError();
    if (mutex_error == ERROR_ALREADY_EXISTS) {
        result->state = GUI_STATE_OTHER_BUSY;
        result->win32_error = ERROR_BUSY;
        CloseHandle(operation_mutex);
        operation_mutex = NULL;
        goto complete;
    }

    if (context->job == GUI_JOB_STATUS) {
        result->state = ProbeGuiState(&result->win32_error);
        result->controller_result = EXIT_OK;
    } else if (context->job == GUI_JOB_REPAIR_SERVICE) {
        if (RunElevatedServiceRepair(
                context->window,
                &result->win32_error,
                &result->repair_cancelled)) {
            result->state = ProbeGuiState(&result->win32_error);
            result->controller_result = EXIT_OK;
        } else {
            enum GameSdkAvailability availability;
            DWORD process_id;
            availability = QueryGameSdkAvailability(&error, &process_id);
            if (availability == GAME_SDK_MISSING) {
                result->state = GUI_STATE_SERVICE_MISSING;
            } else if (availability == GAME_SDK_RUNNING) {
                result->state = GUI_STATE_ENDPOINT_UNAVAILABLE;
            } else if (availability == GAME_SDK_STARTING) {
                result->state = GUI_STATE_SERVICE_STARTING;
            } else if (availability == GAME_SDK_STOPPED) {
                result->state = GUI_STATE_SERVICE_STOPPED;
            } else {
                result->state = GUI_STATE_ERROR;
            }
        }
    } else {
        enum GameSdkAvailability availability;
        DWORD process_id;
        WCHAR marker_path[MAX_PATH];
        AuraClient client;

        availability = QueryGameSdkAvailability(&error, &process_id);
        if (availability != GAME_SDK_RUNNING) {
            result->win32_error = error;
            result->state = availability == GAME_SDK_MISSING
                ? GUI_STATE_SERVICE_MISSING
                : (availability == GAME_SDK_STARTING
                    ? GUI_STATE_SERVICE_STARTING
                    : GUI_STATE_SERVICE_STOPPED);
            goto release_operation;
        }
        if (!BuildMarkerPath(
                marker_path,
                sizeof(marker_path) / sizeof(marker_path[0]))) {
            result->win32_error = GetLastError();
            result->state = GUI_STATE_ERROR;
            goto release_operation;
        }
        if (!AuraClientOpen(&client, &error)) {
            result->win32_error = error;
            result->state = GUI_STATE_ENDPOINT_UNAVAILABLE;
            goto release_operation;
        }

        if (context->job == GUI_JOB_TURN_ON ||
            context->job == GUI_JOB_FORCE_RELEASE) {
            result->controller_result = TurnOn(
                &client,
                marker_path,
                context->job == GUI_JOB_FORCE_RELEASE,
                TRUE);
        } else {
            result->controller_result = TurnOff(&client, marker_path, TRUE);
        }
        AuraClientClose(&client);
        if (result->controller_result == EXIT_OK) {
            result->state = (context->job == GUI_JOB_TURN_ON ||
                             context->job == GUI_JOB_FORCE_RELEASE)
                ? GUI_STATE_ON
                : GUI_STATE_OFF;
        } else if (result->controller_result == EXIT_STATUS_EXTERNAL) {
            result->state = GUI_STATE_EXTERNAL;
        } else {
            result->state = ProbeGuiState(&result->win32_error);
        }
    }

release_operation:
    if (operation_mutex != NULL) {
        ReleaseMutex(operation_mutex);
        CloseHandle(operation_mutex);
        operation_mutex = NULL;
    }

complete:
    if (!PostMessageW(
            context->window,
            WM_GUI_JOB_DONE,
            0,
            (LPARAM)result)) {
        HeapFree(GetProcessHeap(), 0, result);
    }
    HeapFree(GetProcessHeap(), 0, context);
    return 0;
}

static void UpdateGuiControls(HWND window, GuiWindowState *state)
{
    BOOL host_enabled = !state->busy &&
        (state->display_state == GUI_STATE_ON ||
         state->display_state == GUI_STATE_OFF);
    BOOL show_action = FALSE;
    LPCWSTR action_text = L"重新检测";

    EnableWindow(state->host_switch, host_enabled);
    if (!state->busy) {
        switch (state->display_state) {
        case GUI_STATE_SERVICE_STOPPED:
            show_action = TRUE;
            action_text = L"重新启动 ASUS 服务";
            break;
        case GUI_STATE_ENDPOINT_UNAVAILABLE:
            show_action = TRUE;
            action_text = L"重新启动 ASUS 服务";
            break;
        case GUI_STATE_EXTERNAL:
        case GUI_STATE_ERROR:
            show_action = TRUE;
            break;
        case GUI_STATE_RECOVERY_NEEDED:
            show_action = TRUE;
            action_text = L"完成上次关灯";
            break;
        case GUI_STATE_AMBIGUOUS:
            show_action = TRUE;
            action_text = L"归还 Aura 控制权";
            break;
        default:
            break;
        }
    }
    SetWindowTextW(state->action_button, action_text);
    ShowWindow(state->action_button, show_action ? SW_SHOWNA : SW_HIDE);
    InvalidateRect(state->host_switch, NULL, TRUE);
    InvalidateRect(state->action_button, NULL, TRUE);
    InvalidateRect(window, NULL, FALSE);
}

static void SetGuiStatusText(GuiWindowState *state,
                             enum GuiDisplayState display_state,
                             BOOL repair_cancelled)
{
    LPCWSTR text;
    switch (display_state) {
    case GUI_STATE_CHECKING:
        text = L"正在读取 ASUS 灯光状态…";
        break;
    case GUI_STATE_ON:
        text = L"主机灯光已开启（Aura 默认灯效）";
        break;
    case GUI_STATE_OFF:
        text = L"主机灯光已关闭";
        break;
    case GUI_STATE_BUSY:
        if (state->active_job == GUI_JOB_TURN_OFF) {
            text = L"正在关闭灯光；首次硬件扫描可能需要约 5 秒…";
        } else if (state->active_job == GUI_JOB_TURN_ON ||
                   state->active_job == GUI_JOB_FORCE_RELEASE) {
            text = L"正在恢复 Aura 默认灯效…";
        } else {
            text = L"正在请求管理员权限并修复 ASUS 服务…";
        }
        break;
    case GUI_STATE_OTHER_BUSY:
        text = L"另一项灯光操作正在进行，稍后会自动重试。";
        break;
    case GUI_STATE_EXTERNAL:
        text = L"Aura 正由其他程序控制；本工具不会强制抢占。";
        break;
    case GUI_STATE_AMBIGUOUS:
        text = L"上次接管结果不确定；可选择归还 Aura 控制权。";
        break;
    case GUI_STATE_RECOVERY_NEEDED:
        text = L"上一次关灯没有完整结束，可安全地继续完成。";
        break;
    case GUI_STATE_SERVICE_MISSING:
        text = L"未安装 ASUS GameSDK Service，请修复 Armoury Crate。";
        break;
    case GUI_STATE_SERVICE_STOPPED:
        text = repair_cancelled
            ? L"已取消服务启动；灯光状态没有改变。"
            : L"ASUS GameSDK 服务已停止，需要重新启动。";
        break;
    case GUI_STATE_SERVICE_STARTING:
        text = L"ASUS 灯控服务正在启动，稍后会自动重试。";
        break;
    case GUI_STATE_ENDPOINT_UNAVAILABLE:
        text = repair_cancelled
            ? L"已取消服务重启；灯光状态没有改变。"
            : L"ASUS 服务仍在运行，但灯控接口无响应，需要重新启动。";
        break;
    case GUI_STATE_ERROR:
    default:
        text = L"无法确认当前灯光状态；本次没有盲目切换。";
        break;
    }
    StringCchCopyW(
        state->status_text,
        sizeof(state->status_text) / sizeof(state->status_text[0]),
        text);
}

static BOOL StartGuiJob(HWND window,
                        GuiWindowState *state,
                        enum GuiJobKind job)
{
    GuiJobContext *context;
    HANDLE thread;
    DWORD error;

    if (state->busy) {
        return FALSE;
    }
    KillTimer(window, GUI_RETRY_TIMER);
    context = (GuiJobContext *)HeapAlloc(
        GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*context));
    if (context == NULL) {
        state->display_state = GUI_STATE_ERROR;
        SetGuiStatusText(state, state->display_state, FALSE);
        UpdateGuiControls(window, state);
        return FALSE;
    }
    context->window = window;
    context->job = job;
    state->busy = TRUE;
    state->active_job = job;
    state->display_state = job == GUI_JOB_STATUS
        ? GUI_STATE_CHECKING
        : GUI_STATE_BUSY;
    SetGuiStatusText(state, state->display_state, FALSE);
    UpdateGuiControls(window, state);

    thread = CreateThread(NULL, 0, GuiWorkerThread, context, 0, NULL);
    if (thread == NULL) {
        error = GetLastError();
        (void)error;
        HeapFree(GetProcessHeap(), 0, context);
        state->busy = FALSE;
        state->display_state = GUI_STATE_ERROR;
        SetGuiStatusText(state, state->display_state, FALSE);
        UpdateGuiControls(window, state);
        return FALSE;
    }
    CloseHandle(thread);
    return TRUE;
}

static void ApplyGuiJobResult(HWND window,
                              GuiWindowState *state,
                              GuiJobResult *result,
                              DWORD fallback_error)
{
    BOOL repair_cancelled = FALSE;
    enum GuiDisplayState display_state = GUI_STATE_ERROR;

    if (result != NULL) {
        display_state = result->state;
        repair_cancelled = result->repair_cancelled;
        if (display_state == GUI_STATE_ON) {
            state->lights_on = TRUE;
        } else if (display_state == GUI_STATE_OFF) {
            state->lights_on = FALSE;
        }
    } else {
        (void)fallback_error;
    }

    state->busy = FALSE;
    state->display_state = display_state;
    SetGuiStatusText(state, display_state, repair_cancelled);
    if (display_state == GUI_STATE_SERVICE_STARTING ||
        display_state == GUI_STATE_OTHER_BUSY) {
        SetTimer(window, GUI_RETRY_TIMER, 1000, NULL);
    }

    if (state->close_when_idle) {
        DestroyWindow(window);
        return;
    }
    UpdateGuiControls(window, state);
}

static COLORREF GuiStatusColor(enum GuiDisplayState state)
{
    switch (state) {
    case GUI_STATE_ON:
    case GUI_STATE_OFF:
        return RGB(52, 120, 70);
    case GUI_STATE_CHECKING:
    case GUI_STATE_BUSY:
    case GUI_STATE_SERVICE_STARTING:
    case GUI_STATE_OTHER_BUSY:
        return RGB(95, 99, 104);
    default:
        return RGB(176, 55, 55);
    }
}

static void PaintGuiContent(HWND window,
                            GuiWindowState *state,
                            HDC dc,
                            const RECT *client)
{
    RECT rectangle;
    HGDIOBJ old_font;
    int margin = ScaleForDpi(state->dpi, 22);
    int text_right = client->right - ScaleForDpi(state->dpi, 100);

    FillSolidRect(dc, client, RGB(242, 242, 247));
    SetBkMode(dc, TRANSPARENT);

    old_font = SelectAvailableFont(dc, state->title_font);
    SetTextColor(dc, RGB(28, 28, 30));
    SetRect(
        &rectangle,
        margin,
        ScaleForDpi(state->dpi, 18),
        client->right - margin,
        ScaleForDpi(state->dpi, 56));
    DrawTextW(dc, L"灯光控制", -1, &rectangle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    SelectAvailableFont(dc, state->detail_font);
    SetTextColor(dc, RGB(99, 99, 102));
    SetRect(
        &rectangle,
        margin,
        ScaleForDpi(state->dpi, 55),
        client->right - margin,
        ScaleForDpi(state->dpi, 78));
    DrawTextW(
        dc,
        L"轻触开关即可控制，不需要打开 Armoury Crate",
        -1,
        &rectangle,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    SetRect(
        &rectangle,
        ScaleForDpi(state->dpi, 18),
        ScaleForDpi(state->dpi, 86),
        client->right - ScaleForDpi(state->dpi, 18),
        ScaleForDpi(state->dpi, 160));
    FillRoundedRect(dc, &rectangle, ScaleForDpi(state->dpi, 18), RGB(255, 255, 255));

    SelectAvailableFont(dc, state->body_font);
    SetTextColor(dc, RGB(28, 28, 30));
    SetRect(
        &rectangle,
        ScaleForDpi(state->dpi, 34),
        ScaleForDpi(state->dpi, 98),
        text_right,
        ScaleForDpi(state->dpi, 122));
    DrawTextW(dc, L"主机灯光", -1, &rectangle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    SelectAvailableFont(dc, state->detail_font);
    SetTextColor(dc, RGB(99, 99, 102));
    SetRect(
        &rectangle,
        ScaleForDpi(state->dpi, 34),
        ScaleForDpi(state->dpi, 123),
        text_right,
        ScaleForDpi(state->dpi, 151));
    DrawTextW(
        dc,
        L"主板、显卡、内存和 ARGB 灯带",
        -1,
        &rectangle,
        DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectAvailableFont(dc, state->detail_font);
    SetTextColor(dc, GuiStatusColor(state->display_state));
    SetRect(
        &rectangle,
        margin,
        ScaleForDpi(state->dpi, 175),
        client->right - margin,
        ScaleForDpi(state->dpi, 210));
    DrawTextW(
        dc,
        state->status_text,
        -1,
        &rectangle,
        DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);

    SelectObject(dc, old_font);
    (void)window;
}

static void PaintGuiWindow(HWND window, GuiWindowState *state)
{
    PAINTSTRUCT paint;
    RECT client;
    HDC target = BeginPaint(window, &paint);
    HDC memory = NULL;
    HBITMAP bitmap = NULL;
    HGDIOBJ old_bitmap = NULL;

    GetClientRect(window, &client);
    memory = CreateCompatibleDC(target);
    if (memory != NULL) {
        bitmap = CreateCompatibleBitmap(
            target,
            client.right - client.left,
            client.bottom - client.top);
    }
    if (memory != NULL && bitmap != NULL) {
        old_bitmap = SelectObject(memory, bitmap);
        PaintGuiContent(window, state, memory, &client);
        BitBlt(
            target,
            0,
            0,
            client.right - client.left,
            client.bottom - client.top,
            memory,
            0,
            0,
            SRCCOPY);
        SelectObject(memory, old_bitmap);
    } else {
        PaintGuiContent(window, state, target, &client);
    }
    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    EndPaint(window, &paint);
}

static void DrawSwitchControl(const DRAWITEMSTRUCT *item,
                              const GuiWindowState *state)
{
    RECT background = item->rcItem;
    RECT track;
    RECT thumb;
    BOOL on = state->lights_on;
    BOOL disabled = (item->itemState & ODS_DISABLED) != 0;
    COLORREF track_color;
    int inset = ScaleForDpi(state->dpi, 2);
    int thumb_size;

    FillSolidRect(item->hDC, &background, RGB(255, 255, 255));
    track = background;
    InflateRect(&track, -inset, -inset);
    track_color = on
        ? RGB(52, 199, 89)
        : (disabled ? RGB(209, 209, 214) : RGB(174, 174, 178));
    FillRoundedRect(
        item->hDC,
        &track,
        track.bottom - track.top,
        track_color);

    thumb_size = track.bottom - track.top - ScaleForDpi(state->dpi, 4);
    thumb.top = track.top + ScaleForDpi(state->dpi, 2);
    thumb.bottom = thumb.top + thumb_size;
    if (on) {
        thumb.right = track.right - ScaleForDpi(state->dpi, 2);
        thumb.left = thumb.right - thumb_size;
    } else {
        thumb.left = track.left + ScaleForDpi(state->dpi, 2);
        thumb.right = thumb.left + thumb_size;
    }
    FillRoundedRect(item->hDC, &thumb, thumb_size, RGB(255, 255, 255));

    if ((item->itemState & ODS_FOCUS) != 0) {
        RECT focus = background;
        InflateRect(&focus, -1, -1);
        DrawFocusRect(item->hDC, &focus);
    }
}

static void DrawActionControl(const DRAWITEMSTRUCT *item,
                              const GuiWindowState *state)
{
    RECT background = item->rcItem;
    RECT button = item->rcItem;
    RECT text_rectangle;
    WCHAR text[96];
    HGDIOBJ old_font;
    COLORREF color = (item->itemState & ODS_DISABLED) != 0
        ? RGB(174, 174, 178)
        : RGB(0, 122, 255);

    FillSolidRect(item->hDC, &background, RGB(242, 242, 247));
    InflateRect(&button, -1, -1);
    FillRoundedRect(
        item->hDC,
        &button,
        ScaleForDpi(state->dpi, 12),
        color);
    GetWindowTextW(item->hwndItem, text, (int)(sizeof(text) / sizeof(text[0])));
    text_rectangle = button;
    old_font = SelectAvailableFont(item->hDC, state->detail_font);
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, RGB(255, 255, 255));
    DrawTextW(
        item->hDC,
        text,
        -1,
        &text_rectangle,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(item->hDC, old_font);
    if ((item->itemState & ODS_FOCUS) != 0) {
        RECT focus = button;
        InflateRect(&focus, -3, -3);
        DrawFocusRect(item->hDC, &focus);
    }
}

static LRESULT CALLBACK GuiWindowProcedure(HWND window,
                                           UINT message,
                                           WPARAM wparam,
                                           LPARAM lparam)
{
    GuiWindowState *state = (GuiWindowState *)GetWindowLongPtrW(
        window, GWLP_USERDATA);

    if (message == WM_NCCREATE) {
        CREATESTRUCTW *creation = (CREATESTRUCTW *)lparam;
        state = (GuiWindowState *)creation->lpCreateParams;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)state);
    }

    if (state == NULL) {
        return DefWindowProcW(window, message, wparam, lparam);
    }

    switch (message) {
    case WM_CREATE:
        state->dpi = QueryWindowDpi(window);
        RecreateGuiFonts(state);
        state->display_state = GUI_STATE_CHECKING;
        SetGuiStatusText(state, state->display_state, FALSE);
        state->host_switch = CreateWindowExW(
            0,
            L"BUTTON",
            L"主机灯光开关",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            0, 0, 0, 0,
            window,
            (HMENU)(INT_PTR)GUI_ID_HOST_SWITCH,
            NULL,
            NULL);
        state->action_button = CreateWindowExW(
            0,
            L"BUTTON",
            L"重新检测",
            WS_CHILD | WS_TABSTOP | BS_OWNERDRAW,
            0, 0, 0, 0,
            window,
            (HMENU)(INT_PTR)GUI_ID_ACTION_BUTTON,
            NULL,
            NULL);
        if (state->host_switch == NULL || state->action_button == NULL) {
            return -1;
        }
        EnableWindow(state->host_switch, FALSE);
        LayoutGuiChildren(window, state);
        return 0;

    case WM_GUI_START:
        StartGuiJob(window, state, GUI_JOB_STATUS);
        return 0;

    case WM_SIZE:
        LayoutGuiChildren(window, state);
        return 0;

    case WM_DPICHANGED: {
        RECT *suggested = (RECT *)lparam;
        state->dpi = HIWORD(wparam);
        if (state->dpi == 0) {
            state->dpi = 96;
        }
        RecreateGuiFonts(state);
        SetWindowPos(
            window,
            NULL,
            suggested->left,
            suggested->top,
            suggested->right - suggested->left,
            suggested->bottom - suggested->top,
            SWP_NOACTIVATE | SWP_NOZORDER);
        LayoutGuiChildren(window, state);
        InvalidateRect(window, NULL, TRUE);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
        PaintGuiWindow(window, state);
        return 0;

    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *)lparam;
        if (item->CtlID == GUI_ID_HOST_SWITCH) {
            DrawSwitchControl(item, state);
            return TRUE;
        }
        if (item->CtlID == GUI_ID_ACTION_BUTTON) {
            DrawActionControl(item, state);
            return TRUE;
        }
        break;
    }

    case WM_COMMAND:
        if (HIWORD(wparam) == BN_CLICKED) {
            int control_id = LOWORD(wparam);
            if (control_id == GUI_ID_HOST_SWITCH && !state->busy) {
                if (state->display_state == GUI_STATE_ON) {
                    StartGuiJob(window, state, GUI_JOB_TURN_OFF);
                } else if (state->display_state == GUI_STATE_OFF) {
                    StartGuiJob(window, state, GUI_JOB_TURN_ON);
                }
                return 0;
            }
            if (control_id == GUI_ID_ACTION_BUTTON && !state->busy) {
                if (state->display_state == GUI_STATE_SERVICE_STOPPED ||
                    state->display_state == GUI_STATE_ENDPOINT_UNAVAILABLE) {
                    StartGuiJob(window, state, GUI_JOB_REPAIR_SERVICE);
                } else if (state->display_state == GUI_STATE_RECOVERY_NEEDED) {
                    StartGuiJob(window, state, GUI_JOB_TURN_OFF);
                } else if (state->display_state == GUI_STATE_AMBIGUOUS) {
                    int answer = MessageBoxW(
                        window,
                        L"上一次 Aura 接管请求的结果无法确认。\n\n"
                        L"归还控制权会恢复默认灯效，但也可能中断刚刚启动的其他灯效程序。"
                        L"是否继续？",
                        APP_TITLE,
                        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
                    if (answer == IDYES) {
                        StartGuiJob(window, state, GUI_JOB_FORCE_RELEASE);
                    }
                } else {
                    StartGuiJob(window, state, GUI_JOB_STATUS);
                }
                return 0;
            }
        }
        break;

    case WM_TIMER:
        if (wparam == GUI_RETRY_TIMER && !state->busy) {
            KillTimer(window, GUI_RETRY_TIMER);
            StartGuiJob(window, state, GUI_JOB_STATUS);
            return 0;
        }
        break;

    case WM_GUI_JOB_DONE: {
        GuiJobResult *result = (GuiJobResult *)lparam;
        ApplyGuiJobResult(window, state, result, (DWORD)wparam);
        if (result != NULL) {
            HeapFree(GetProcessHeap(), 0, result);
        }
        return 0;
    }

    case WM_CLOSE:
        if (state->busy) {
            state->close_when_idle = TRUE;
            ShowWindow(window, SW_HIDE);
        } else {
            DestroyWindow(window);
        }
        return 0;

    case WM_DESTROY:
        KillTimer(window, GUI_RETRY_TIMER);
        PostQuitMessage(0);
        return 0;

    case WM_NCDESTROY:
        DeleteGuiFonts(state);
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        break;

    default:
        break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static int RunGui(HINSTANCE instance, int show_command)
{
    HANDLE gui_mutex;
    DWORD mutex_error;
    WNDCLASSEXW window_class;
    GuiWindowState state;
    RECT window_rectangle;
    HWND window;
    MSG message;
    int get_result;
    int attempt;
    UINT initial_dpi;

    gui_mutex = CreateMutexW(NULL, FALSE, GUI_MUTEX_NAME);
    if (gui_mutex == NULL) {
        return EXIT_ERROR;
    }
    mutex_error = GetLastError();
    if (mutex_error == ERROR_ALREADY_EXISTS) {
        HWND existing = NULL;
        for (attempt = 0; attempt < 8 && existing == NULL; ++attempt) {
            existing = FindWindowW(GUI_CLASS_NAME, APP_TITLE);
            if (existing == NULL) {
                Sleep(25);
            }
        }
        if (existing != NULL) {
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        CloseHandle(gui_mutex);
        return EXIT_OK;
    }

    ZeroMemory(&window_class, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_DBLCLKS;
    window_class.lpfnWndProc = GuiWindowProcedure;
    window_class.hInstance = instance;
    window_class.hIcon = (HICON)LoadImageW(
        instance,
        MAKEINTRESOURCEW(IDI_APP_ICON),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),
        GetSystemMetrics(SM_CYICON),
        LR_DEFAULTCOLOR | LR_SHARED);
    if (window_class.hIcon == NULL) {
        window_class.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    }
    window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    window_class.hbrBackground = NULL;
    window_class.lpszClassName = GUI_CLASS_NAME;
    window_class.hIconSm = (HICON)LoadImageW(
        instance,
        MAKEINTRESOURCEW(IDI_APP_ICON),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR | LR_SHARED);
    if (window_class.hIconSm == NULL) {
        window_class.hIconSm = window_class.hIcon;
    }
    if (RegisterClassExW(&window_class) == 0 &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        CloseHandle(gui_mutex);
        return EXIT_ERROR;
    }

    ZeroMemory(&state, sizeof(state));
    initial_dpi = QueryWindowDpi(NULL);
    SetRect(
        &window_rectangle,
        0,
        0,
        ScaleForDpi(initial_dpi, 460),
        ScaleForDpi(initial_dpi, 258));
    AdjustWindowRectEx(
        &window_rectangle,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        FALSE,
        WS_EX_CONTROLPARENT);

    window = CreateWindowExW(
        WS_EX_CONTROLPARENT,
        GUI_CLASS_NAME,
        APP_TITLE,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        window_rectangle.right - window_rectangle.left,
        window_rectangle.bottom - window_rectangle.top,
        NULL,
        NULL,
        instance,
        &state);
    if (window == NULL) {
        CloseHandle(gui_mutex);
        return EXIT_ERROR;
    }

    ShowWindow(window, show_command);
    UpdateWindow(window);
    PostMessageW(window, WM_GUI_START, 0, 0);

    while ((get_result = GetMessageW(&message, NULL, 0, 0)) > 0) {
        if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    CloseHandle(gui_mutex);
    return get_result < 0 ? EXIT_ERROR : EXIT_OK;
}

static AppOptions ParseOptions(void)
{
    AppOptions options;
    LPWSTR *arguments;
    int argument_count;
    int index;
    BOOL action_seen = FALSE;

    options.action = ACTION_GUI;
    options.quiet = FALSE;
    options.valid = TRUE;
    arguments = CommandLineToArgvW(GetCommandLineW(), &argument_count);
    if (arguments == NULL) {
        options.valid = FALSE;
        return options;
    }

    for (index = 1; index < argument_count; ++index) {
        LPCWSTR argument = arguments[index];
        enum Action parsed_action = ACTION_GUI;
        BOOL is_action = TRUE;
        if (lstrcmpiW(argument, L"--gui") == 0 ||
            lstrcmpiW(argument, L"gui") == 0) {
            parsed_action = ACTION_GUI;
        } else if (lstrcmpiW(argument, L"--on") == 0 ||
            lstrcmpiW(argument, L"on") == 0) {
            parsed_action = ACTION_ON;
        } else if (lstrcmpiW(argument, L"--off") == 0 ||
                   lstrcmpiW(argument, L"off") == 0) {
            parsed_action = ACTION_OFF;
        } else if (lstrcmpiW(argument, L"--toggle") == 0 ||
                   lstrcmpiW(argument, L"toggle") == 0) {
            parsed_action = ACTION_TOGGLE;
        } else if (lstrcmpiW(argument, L"--status") == 0 ||
                   lstrcmpiW(argument, L"status") == 0) {
            parsed_action = ACTION_STATUS;
        } else if (lstrcmpiW(argument, L"--release") == 0 ||
                   lstrcmpiW(argument, L"release") == 0) {
            parsed_action = ACTION_RELEASE;
        } else if (lstrcmpiW(argument, L"--help") == 0 ||
                   lstrcmpiW(argument, L"-h") == 0 ||
                   lstrcmpiW(argument, L"/?") == 0) {
            parsed_action = ACTION_HELP;
        } else if (lstrcmpiW(argument, L"--version") == 0) {
            parsed_action = ACTION_VERSION;
        } else if (lstrcmpiW(argument, L"--quiet") == 0 ||
                   lstrcmpiW(argument, L"-q") == 0) {
            options.quiet = TRUE;
            is_action = FALSE;
        } else {
            options.valid = FALSE;
            is_action = FALSE;
        }

        if (is_action) {
            if (action_seen) {
                options.valid = FALSE;
            } else {
                options.action = parsed_action;
                action_seen = TRUE;
            }
        }
    }

    if (options.quiet && !action_seen) {
        options.valid = FALSE;
    }
    LocalFree(arguments);
    return options;
}

static void ShowHelp(void)
{
    ShowText(
        FALSE,
        MB_ICONINFORMATION,
        L"双击程序：打开轻量灯光控制窗口\n\n"
        L"命令行：\n"
        L"  --gui      打开灯光控制窗口（默认）\n"
        L"  --on       开灯并恢复 Aura 默认灯效\n"
        L"  --off      关闭所有 Aura 主机灯光\n"
        L"  --toggle   在命令行中直接切换\n"
        L"  --status   显示状态\n"
        L"  --release  强制归还 Aura 控制权\n"
        L"  --quiet    不显示错误窗口\n\n"
        L"程序日常运行无需管理员权限，也不会常驻后台；\n"
        L"仅在启动或重新启动 ASUS 服务时会请求 UAC。");
}

int WINAPI wWinMain(HINSTANCE instance,
                    HINSTANCE previous_instance,
                    LPWSTR command_line,
                    int show_command)
{
    AppOptions options;
    HANDLE mutex;
    DWORD mutex_error;
    DWORD error;
    WCHAR marker_path[MAX_PATH];
    AuraClient client;
    int result;

    (void)instance;
    (void)previous_instance;
    (void)command_line;
    (void)show_command;

    options = ParseOptions();
    if (!options.valid) {
        ShowText(
            options.quiet,
            MB_ICONERROR,
            L"命令行参数无效。请使用 --help 查看支持的命令；"
            L"为安全起见，本次没有切换灯光。");
        return EXIT_ERROR;
    }
    if (options.action == ACTION_HELP) {
        ShowHelp();
        return EXIT_OK;
    }
    if (options.action == ACTION_VERSION) {
        ShowText(options.quiet, MB_ICONINFORMATION, L"TUF Light Control 2.1.0");
        return EXIT_OK;
    }
    if (options.action == ACTION_GUI) {
        return RunGui(instance, show_command);
    }

    mutex = CreateMutexW(NULL, TRUE, MUTEX_NAME);
    if (mutex == NULL) {
        ShowWin32Error(options.quiet, L"无法启动灯光控制程序。", GetLastError());
        return EXIT_ERROR;
    }
    mutex_error = GetLastError();
    if (mutex_error == ERROR_ALREADY_EXISTS) {
        ShowText(options.quiet, MB_ICONINFORMATION, L"另一个灯光操作正在进行，请稍候。");
        CloseHandle(mutex);
        return EXIT_BUSY;
    }

    if (!BuildMarkerPath(marker_path, sizeof(marker_path) / sizeof(marker_path[0]))) {
        error = GetLastError();
        ReleaseMutex(mutex);
        CloseHandle(mutex);
        ShowWin32Error(options.quiet, L"无法初始化灯光状态目录。", error);
        return EXIT_ERROR;
    }

    if (!AuraClientOpen(&client, &error)) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
        ShowWin32Error(options.quiet, L"无法连接 ASUS 本地灯控服务。", error);
        return EXIT_ERROR;
    }

    switch (options.action) {
    case ACTION_ON:
        result = TurnOn(&client, marker_path, FALSE, options.quiet);
        break;
    case ACTION_OFF:
        result = TurnOff(&client, marker_path, options.quiet);
        break;
    case ACTION_STATUS:
        result = ShowStatus(&client, marker_path, options.quiet);
        break;
    case ACTION_RELEASE:
        result = TurnOn(&client, marker_path, TRUE, options.quiet);
        break;
    case ACTION_TOGGLE:
    default: {
        HttpResponse response;
        int state;
        enum MarkerState marker_state = ReadMarkerState(marker_path);
        if (!QueryAuraState(&client, &state, &response, &error)) {
            ShowWin32Error(options.quiet, L"无法读取当前灯光状态。", error);
            HttpResponseFree(&response);
            result = EXIT_ERROR;
        } else {
            HttpResponseFree(&response);
            if (state == 0 && marker_state == MARKER_OWNED_OFF) {
                result = TurnOn(&client, marker_path, FALSE, options.quiet);
            } else if (state == 0 && marker_state == MARKER_OWNED_PENDING) {
                result = TurnOff(&client, marker_path, options.quiet);
            } else if (state == 5) {
                result = TurnOff(&client, marker_path, options.quiet);
            } else if (state == 0) {
                ShowText(
                    options.quiet,
                    MB_ICONWARNING,
                    L"Aura 当前由另一个程序控制。\n\n"
                    L"本工具没有抢占它；请先退出其他灯控程序。"
                    L"如确定要强制恢复默认灯效，请使用 --release。");
                result = EXIT_STATUS_EXTERNAL;
            } else {
                ShowAuraError(options.quiet, L"ASUS 灯控服务当前不可用。", state);
                result = EXIT_ERROR;
            }
        }
        break;
    }
    }

    AuraClientClose(&client);
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return result;
}
