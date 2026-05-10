#include "compat.h"
//#include "Log.h"
#include "Macros.h"
#include <string>
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <algorithm>
#include "shlobj.h"
#include "Shlwapi.h"
#include <ws2tcpip.h>
#include <algorithm> 
#include <functional> 
#include <cctype>
#include <locale>

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ws2_32.lib")

#define PIPE_COMMAND_OPEN    0
#define PIPE_COMMAND_CLOSE    1
#define PIPE_COMMAND_WRITE    2
#define PIPE_COMMAND_READ    3
#define PIPE_COMMAND_RESET    4

#define FROM_PIPENAME_TS    "\\\\.\\pipe\\acre_comm_pipe_fromTS"
#define TO_PIPENAME_TS        "\\\\.\\pipe\\acre_comm_pipe_toTS"


HANDLE    writeHandle = INVALID_HANDLE_VALUE;
HANDLE    readHandle = INVALID_HANDLE_VALUE;
SOCKET    socketHandle = INVALID_SOCKET;

BOOL writeConnected, readConnected, socketConnected, socketTransportSelected;



void ClosePipe();

bool IsWineProcess() {
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    return ntdll != NULL && GetProcAddress(ntdll, "wine_get_version") != NULL;
}

unsigned short GetSocketIpcPort() {
    char portBuffer[16] = {};
    const DWORD length = GetEnvironmentVariableA("ACRE2_IPC_PORT", portBuffer, sizeof(portBuffer));
    if (length == 0 || length >= sizeof(portBuffer)) {
        return 19141;
    }

    const int parsed = atoi(portBuffer);
    if (parsed <= 0 || parsed > 65535) {
        return 19141;
    }
    return static_cast<unsigned short>(parsed);
}

bool SocketWriteFrame(const char *payload, const size_t length) {
    if (socketHandle == INVALID_SOCKET) {
        return false;
    }

    const uint32_t networkLength = htonl(static_cast<uint32_t>(length));
    if (send(socketHandle, reinterpret_cast<const char *>(&networkLength), sizeof(networkLength), 0) != sizeof(networkLength)) {
        return false;
    }

    size_t sent = 0;
    while (sent < length) {
        const int count = send(socketHandle, payload + sent, static_cast<int>(length - sent), 0);
        if (count <= 0) {
            return false;
        }
        sent += static_cast<size_t>(count);
    }

    return true;
}

bool SocketReadFrame(std::string &payload) {
    if (socketHandle == INVALID_SOCKET) {
        return false;
    }

    fd_set readSet;
    FD_ZERO(&readSet);
    FD_SET(socketHandle, &readSet);
    timeval timeout{};
    timeout.tv_sec = 0;
    timeout.tv_usec = 0;
    const int ready = select(0, &readSet, NULL, NULL, &timeout);
    if (ready <= 0) {
        payload = "_JERR_NULL";
        return true;
    }

    uint32_t networkLength = 0;
    char *lengthBytes = reinterpret_cast<char *>(&networkLength);
    size_t received = 0;
    while (received < sizeof(networkLength)) {
        const int count = recv(socketHandle, lengthBytes + received, sizeof(networkLength) - received, 0);
        if (count <= 0) {
            return false;
        }
        received += static_cast<size_t>(count);
    }

    const uint32_t length = ntohl(networkLength);
    if (length == 0 || length > 1024 * 1024) {
        return false;
    }

    payload.assign(length, '\0');
    received = 0;
    while (received < payload.size()) {
        const int count = recv(socketHandle, &payload[received], static_cast<int>(payload.size() - received), 0);
        if (count <= 0) {
            return false;
        }
        received += static_cast<size_t>(count);
    }

    return true;
}

bool OpenSocketTransport() {
    if (socketConnected) {
        return true;
    }

    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return false;
    }

    socketHandle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socketHandle == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(GetSocketIpcPort());
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);

    if (connect(socketHandle, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == SOCKET_ERROR) {
        closesocket(socketHandle);
        socketHandle = INVALID_SOCKET;
        WSACleanup();
        return false;
    }

    socketConnected = TRUE;
    socketTransportSelected = TRUE;
    const char handshake[] = "ACRE2_IPC_HELLO 1";
    SocketWriteFrame(handshake, strlen(handshake));
    Sleep(50);
    std::string handshakeResponse;
    SocketReadFrame(handshakeResponse);
    return true;
}

void CloseSocketTransport() {
    if (socketHandle != INVALID_SOCKET) {
        closesocket(socketHandle);
        socketHandle = INVALID_SOCKET;
    }
    socketConnected = FALSE;
    socketTransportSelected = FALSE;
    WSACleanup();
}

extern "C" {
    __declspec (dllexport) void __stdcall RVExtensionVersion(char *output, int outputSize);
    __declspec(dllexport) void __stdcall RVExtension(char *output, int outputSize, const char *function); 
};

void __stdcall RVExtensionVersion(char *output, int outputSize) {
    sprintf_s(output, outputSize - 1, "%s", ACRE_VERSION);
}

inline std::string get_path() {
    char moduleName[MAX_PATH];
    GetModuleFileNameA(NULL, moduleName, MAX_PATH);
    return std::string(moduleName);
}

inline std::string get_cmdline() {
    return std::string(GetCommandLineA());
}

inline std::string get_path(std::string filepath) {
    char drive[_MAX_DRIVE];
    char dir [_MAX_DIR];
    
    _splitpath(
        filepath.c_str(),
        drive,
        dir,
        NULL,
        NULL
        );
    std::string path = std::string(drive) + std::string(dir);

    return path;
}

inline std::string get_quoted(std::string text) {
    std::string::size_type    start_position = 0;
    std::string::size_type    end_position = 0;
    std::string               found_text;

    start_position = text.find("\"");
    if (start_position != std::string::npos)
    {
        ++start_position; // start after the double quotes.
                          // look for end position;
        end_position = text.find("\"");
        if (end_position != std::string::npos)
        {
            found_text = text.substr(start_position, end_position - start_position);
        }
    }
    return found_text;
}
EXTERN_C IMAGE_DOS_HEADER __ImageBase;
inline std::string find_mod_file(std::string filename) {
    char module_path[MAX_PATH];
    GetModuleFileNameA((HINSTANCE)&__ImageBase, module_path, MAX_PATH);

    char drive[_MAX_DRIVE];
    char dir[_MAX_DIR];

    _splitpath(
        module_path,
        drive,
        dir,
        NULL,
        NULL
        );

    std::string path = std::string(drive) + std::string(dir) + "\\" + filename;
    if (!PathFileExistsA(path.c_str())) {
        // No mod path was set, it means they used the mod config. It *DOES* mean it relative to a folder in our path at least. 
        // So, we just search all the local folders

        WIN32_FIND_DATAA data;
        std::string path("*");
        HANDLE hFile = FindFirstFileA(path.c_str(), &data);

        if (hFile == INVALID_HANDLE_VALUE)
            return "";

        while (FindNextFile(hFile, &data) != 0 || GetLastError() != ERROR_NO_MORE_FILES) {
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                std::string fullpath = std::string(data.cFileName) + "\\" + filename;
                if (PathFileExistsA(fullpath.c_str())) {
                    path = fullpath;
                    break;
                }
            }
        }
    }
    return path;
}

void __stdcall RVExtension(char *output, int outputSize, const char *function)
{
    size_t id_length = 1;
    std::string functionStr = std::string(function);
    
    if (functionStr.length() > 1) {
        if (isdigit(functionStr.substr(1, 1).c_str()[0])) {
            id_length = 2;
        }
    }

    std::string id = functionStr.substr(0, id_length);
    std::string params;
    if (functionStr.length() > 1) {
        params = functionStr.substr(id_length, functionStr.length() - id_length);
    }

    int command = atoi(id.c_str());

    switch(command) {
        
        case PIPE_COMMAND_WRITE: {
            if (socketTransportSelected) {
                if (socketConnected && params.length() > 0 && SocketWriteFrame(params.c_str(), params.length())) {
                    strncpy(output, "1", outputSize);
                } else {
                    ClosePipe();
                    strncpy(output, "0", outputSize);
                }
                return;
            }
            if (writeConnected) {
                if (params.length() > 0) {
                    DWORD cbWritten;
                    BOOL ret;
                    //DEBUG("Writing [%s] to pipe [%d]\n", params.c_str(), hPipe);
            
                    // Send a message to the pipe server. 
                    ret = WriteFile( 
                    writeHandle,                  // pipe handle 
                    params.c_str(),                    // message 
                    params.length(),            // message length 
                    &cbWritten,             // bytes written 
                    NULL);                  // not overlapped 
                    if (cbWritten != params.length()) {
                        FlushFileBuffers(writeHandle);
                        //printf("FLUSHING!\n");
                    }
                    //printf("WriteFile: %d %d of %d\n", GetLastError(), cbWritten, params.length());
                    //FlushFileBuffers(hPipe);
                    if ( ! ret) {
                        //DEBUG("WriteFile failed, [%d]\n", GetLastError());
                        ClosePipe();
                        strncpy(output,"0",outputSize);
                        return;
                    }
                    strncpy(output,"1",outputSize);
                }
            } else {
                ClosePipe();
                strncpy(output,"-1",outputSize);
            }
            return;
        }
        case PIPE_COMMAND_READ: {
            if (socketTransportSelected) {
                std::string frame;
                if (socketConnected && SocketReadFrame(frame)) {
                    strncpy(output, frame.c_str(), outputSize);
                } else {
                    ClosePipe();
                    strncpy(output, "_JERR_FALSE", outputSize);
                }
                return;
            }
            if (readConnected) {
                DWORD cbRead;
                constexpr size_t read_length = 4097U;
                char value[read_length]; // Allocate on stack to delegate memory management to compiler,
                // allows up to 4096 char string (+1 to ensure NUL terminated), like initial version

                //DEBUG("Read from pipe [%d]\n", hPipe);
                const BOOL ret = ReadFile(readHandle, (LPVOID)value, sizeof(char) * (read_length - 1U), &cbRead, NULL);
                if (!ret) {
                    const DWORD err = GetLastError();
                    //DEBUG("ReadFile failed, [%08x]\r\n", err);
                    if (err == ERROR_NO_DATA) {
                        strncpy(output, "_JERR_NULL", outputSize);
                    } else {
                        if (err == ERROR_BROKEN_PIPE) {
                            ClosePipe();
                        }
                        strncpy(output, "_JERR_FALSE", outputSize);
                    }
                } else if (cbRead != 0) {
                    //DEBUG("Read data: %s\n", value);

                    if (cbRead >= (size_t)outputSize) {
                        // Prevent buffer overflow
                        cbRead = outputSize - 1U;
                    }

                    // Ensure NUL terminated string (required by strncpy)
                    value[cbRead] = '\0';

                    strncpy(output, value, cbRead);
                } else {
                    //DEBUG("No data read");
                    strncpy(output, "_JERR_NULL", outputSize);
                }
            } else {
                ClosePipe();
                strncpy(output, "_JERR_NOCONNECT", outputSize);
            }
            return;
        }
        case PIPE_COMMAND_OPEN: {
            BOOL ret;
            int tries = 0;
            if (readConnected || writeConnected) {
                ClosePipe();
                //Sleep(100);
            }

            if (IsWineProcess() && OpenSocketTransport()) {
                strncpy(output, "1", outputSize);
                return;
            }

            std::string fromPipeName = FROM_PIPENAME_TS;
            std::string toPipeName = TO_PIPENAME_TS;
            
            if (readHandle != INVALID_HANDLE_VALUE) {
                CloseHandle(readHandle);
                readConnected = false;
            }
            if (!readConnected) {
                while (tries < 1) {
                    readHandle = CreateFileA( 
                        fromPipeName.c_str(),        // pipe name 
                        GENERIC_READ | GENERIC_WRITE, 
                        0,              // no sharing 
                        NULL,           // default security attributes
                        OPEN_EXISTING,  // opens existing pipe 
                        0,              // default attributes 
                        NULL);          // no template file 
                    if (readHandle != INVALID_HANDLE_VALUE) {
                        DWORD dwModeRead = PIPE_NOWAIT | PIPE_READMODE_MESSAGE;
                        ret = SetNamedPipeHandleState( 
                                readHandle,    // pipe handle 
                                &dwModeRead,  // new pipe mode 
                                NULL,     // don't set maximum bytes 
                                NULL);    // don't set maximum time 
                        if ( ! ret) {
                            //printf("READ PIPE MODE ERROR: %d\n", GetLastError());
                            sprintf(output, "Read SetNamedPipeHandleState WinErrCode: %d", GetLastError());
                            return;
                        }
                        //printf("READ CONNECTED\n");
                        readConnected = TRUE;
                        break;
                    } else {
                        if (GetLastError() == ERROR_PIPE_BUSY) {
                            //if (!WaitNamedPipeA(fromPipeName.c_str(), NMPWAIT_USE_DEFAULT_WAIT))
                                 tries++;
                        } else {
                            //printf("READ CONNECT ERROR: %d\n", GetLastError());
                            sprintf(output, "Read CreateFileA WinErrCode: %d", GetLastError());
                            return;
                        }
                    }
                }
                if (!readConnected) {
                    sprintf(output, "Read Loop CreateFileA WinErrCode: %d", GetLastError());
                    return;
                }
            }
            if (writeHandle != INVALID_HANDLE_VALUE) {
                CloseHandle(writeHandle);
                writeConnected = false;
            }
            if (!writeConnected) {
                tries = 0;
                while (tries < 1) {
                    writeHandle = CreateFileA( 
                        toPipeName.c_str(),        // pipe name 
                        GENERIC_WRITE | GENERIC_READ,
                        0,              // no sharing 
                        NULL,           // default security attributes
                        OPEN_EXISTING,  // opens existing pipe 
                        0,              // default attributes 
                        NULL);          // no template file 

                    if (writeHandle != INVALID_HANDLE_VALUE) {
                        DWORD dwModeWrite = PIPE_READMODE_MESSAGE;
                        ret = SetNamedPipeHandleState( 
                                writeHandle,    // pipe handle 
                                &dwModeWrite,  // new pipe mode 
                                NULL,     // don't set maximum bytes 
                                NULL);    // don't set maximum time 
                        if ( ! ret) {
                            //printf("WRITE PIPE MODE ERROR: %d\n", GetLastError());
                            sprintf(output, "Write SetNamedPipeHandleState WinErrCode: %d", GetLastError());
                            return;
                        }
                        writeConnected = TRUE;
                        break;
                        //printf("WRITE CONNECTED\n");
                    } else {
                        if (GetLastError() == ERROR_PIPE_BUSY) {
                            //if (!WaitNamedPipeA(fromPipeName.c_str(), NMPWAIT_USE_DEFAULT_WAIT))
                                 tries++;
                        } else {
                            sprintf(output, "Write CreateFileA WinErrCode: %d", GetLastError());
                            return;
                        }
                    }
                }
                if (!writeConnected) {
                    sprintf(output, "Write Loop CreateFileA WinErrCode: %d", GetLastError());
                    return;
                }
            }
            if (writeConnected && readConnected) {
                strncpy(output,"1",outputSize);
            } else {
                strncpy(output,"0",outputSize);
            }
            return;
        }
        case PIPE_COMMAND_CLOSE: {
            //printf("CLOSING\n");
            ClosePipe();
            return;
        }
        case PIPE_COMMAND_RESET: {
            ClosePipe();
            writeHandle = INVALID_HANDLE_VALUE;
            readHandle = INVALID_HANDLE_VALUE;
            return;
        }
        default:
            return;
    }
}

void ClosePipe() {
    CloseSocketTransport();

    if (writeHandle != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(writeHandle);
        DisconnectNamedPipe(writeHandle);
        CloseHandle(writeHandle);
        writeHandle = INVALID_HANDLE_VALUE;
    }
    if (readHandle != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(readHandle);
        DisconnectNamedPipe(readHandle);
        CloseHandle(readHandle);
        readHandle = INVALID_HANDLE_VALUE;
    }

    writeConnected = FALSE;
    readConnected = FALSE;
}


void Init(void) {
    //g_Log = (Log *)new Log("ACRE2Arma.log");
    //LOG("* Logging engine initialized.");
    writeConnected = FALSE;
    readConnected = FALSE;
    socketConnected = FALSE;
    socketTransportSelected = FALSE;
}

void Cleanup(void) {

}


BOOL APIENTRY DllMain( HMODULE hModule,
                       DWORD  ul_reason_for_call,
                       LPVOID lpReserved
                     )
{
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
        Init();
        break;
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    case DLL_PROCESS_DETACH:
        Cleanup();
        break;
    }
    return TRUE;
}
