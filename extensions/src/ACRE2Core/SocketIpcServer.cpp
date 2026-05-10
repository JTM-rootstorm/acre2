#include "SocketIpcServer.h"

#include "Engine.h"
#include "Log.h"
#include "RpcEngine.h"
#include "TextMessage.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
constexpr unsigned short kDefaultPort = 19141;
constexpr size_t kMaxFrameSize = 1024 * 1024;
constexpr char kHandshake[] = "ACRE2_IPC_HELLO 1";
constexpr char kHandshakeOk[] = "ACRE2_IPC_OK 1";

unsigned short readPort() {
    const char *portValue = std::getenv("ACRE2_IPC_PORT");
    if (portValue == nullptr || *portValue == '\0') {
        return kDefaultPort;
    }

    char *end = nullptr;
    const long parsed = std::strtol(portValue, &end, 10);
    if (*end != '\0' || parsed <= 0 || parsed > 65535) {
        return kDefaultPort;
    }

    return static_cast<unsigned short>(parsed);
}
}

CSocketIpcServer::CSocketIpcServer()
    : m_id(0),
      m_connected(false),
      m_shuttingDown(false),
      m_listenSocket(-1),
      m_port(readPort()) {}

CSocketIpcServer::~CSocketIpcServer() {
    shutdown();
}

acre::Result CSocketIpcServer::initialize() {
    if (m_thread.joinable()) {
        return acre::Result::ok;
    }

    m_shuttingDown.store(false);
    m_thread = std::thread(&CSocketIpcServer::acceptLoop, this);
    LOG("Socket IPC server starting on 127.0.0.1:%u", m_port);
    return acre::Result::ok;
}

acre::Result CSocketIpcServer::shutdown() {
    m_shuttingDown.store(true);
    setConnected(false);

    if (m_listenSocket >= 0) {
        closeSocket(m_listenSocket);
        m_listenSocket = -1;
    }

    const int wakeSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (wakeSocket >= 0) {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(m_port);
        inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
        connect(wakeSocket, reinterpret_cast<sockaddr *>(&address), sizeof(address));
        closeSocket(wakeSocket);
    }

    if (m_thread.joinable()) {
        m_thread.join();
    }

    IMessage *queued = nullptr;
    while (m_sendQueue.try_pop(queued)) {
        delete queued;
    }

    return acre::Result::ok;
}

void CSocketIpcServer::acceptLoop() {
    m_listenSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (m_listenSocket < 0) {
        LOG("Socket IPC server socket() failed: %s", std::strerror(errno));
        return;
    }

    int one = 1;
    setsockopt(m_listenSocket, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(m_port);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);

    if (bind(m_listenSocket, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0) {
        LOG("Socket IPC bind failed on 127.0.0.1:%u: %s", m_port, std::strerror(errno));
        closeSocket(m_listenSocket);
        m_listenSocket = -1;
        return;
    }

    if (listen(m_listenSocket, 1) != 0) {
        LOG("Socket IPC listen failed: %s", std::strerror(errno));
        closeSocket(m_listenSocket);
        m_listenSocket = -1;
        return;
    }

    LOG("Socket IPC server bound to loopback only");
    while (!m_shuttingDown.load()) {
        sockaddr_in clientAddress{};
        socklen_t clientAddressSize = sizeof(clientAddress);
        const int clientSocket = accept(m_listenSocket, reinterpret_cast<sockaddr *>(&clientAddress), &clientAddressSize);
        if (clientSocket < 0) {
            if (!m_shuttingDown.load()) {
                Sleep(250);
            }
            continue;
        }

        char addrBuffer[INET_ADDRSTRLEN] = {};
        inet_ntop(AF_INET, &clientAddress.sin_addr, addrBuffer, sizeof(addrBuffer));
        if (std::strcmp(addrBuffer, "127.0.0.1") != 0) {
            LOG("Rejected non-loopback IPC client: %s", addrBuffer);
            closeSocket(clientSocket);
            continue;
        }

        clientLoop(clientSocket);
    }
}

void CSocketIpcServer::clientLoop(const int clientSocket) {
    LOG("Socket IPC client connected");
    setConnected(true);
    CEngine::getInstance()->getSoundEngine()->onClientGameConnected();

    while (!m_shuttingDown.load() && getConnected()) {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(clientSocket, &readSet);
        timeval timeout{};
        timeout.tv_sec = 0;
        timeout.tv_usec = 10000;

        const int ready = select(clientSocket + 1, &readSet, nullptr, nullptr, &timeout);
        if (ready > 0 && FD_ISSET(clientSocket, &readSet)) {
            std::vector<unsigned char> payload;
            if (!readFrame(clientSocket, payload)) {
                break;
            }

            if (payload.size() == std::strlen(kHandshake) &&
                std::equal(payload.begin(), payload.end(), kHandshake)) {
                writeFrame(clientSocket, reinterpret_cast<const unsigned char *>(kHandshakeOk), std::strlen(kHandshakeOk));
            } else if (!payload.empty()) {
                handleMessage(payload.data(), payload.size());
            }
        } else if (ready < 0 && errno != EINTR) {
            break;
        }

        IMessage *message = nullptr;
        while (m_sendQueue.try_pop(message)) {
            if (message != nullptr) {
                writeFrame(clientSocket, message->getData(), message->getLength());
                delete message;
            }
        }
    }

    closeSocket(clientSocket);
    setConnected(false);
    CEngine::getInstance()->getClient()->moveToPreviousChannel();
    CEngine::getInstance()->getSoundEngine()->onClientGameDisconnected();
    LOG("Socket IPC client disconnected; waiting for reconnect");
    Sleep(250);
}

bool CSocketIpcServer::readFrame(const int socket, std::vector<unsigned char> &payload) {
    std::uint32_t networkLength = 0;
    unsigned char *lengthBytes = reinterpret_cast<unsigned char *>(&networkLength);
    size_t received = 0;
    while (received < sizeof(networkLength)) {
        const ssize_t count = recv(socket, lengthBytes + received, sizeof(networkLength) - received, 0);
        if (count <= 0) {
            return false;
        }
        received += static_cast<size_t>(count);
    }

    const std::uint32_t length = ntohl(networkLength);
    if (length == 0 || length > kMaxFrameSize) {
        LOG("Socket IPC rejected frame length: %u", length);
        return false;
    }

    payload.resize(length);
    received = 0;
    while (received < payload.size()) {
        const ssize_t count = recv(socket, payload.data() + received, payload.size() - received, 0);
        if (count <= 0) {
            return false;
        }
        received += static_cast<size_t>(count);
    }

    return true;
}

bool CSocketIpcServer::writeFrame(const int socket, const unsigned char *data, const size_t length) {
    const std::uint32_t networkLength = htonl(static_cast<std::uint32_t>(length));
    const unsigned char *lengthBytes = reinterpret_cast<const unsigned char *>(&networkLength);

    size_t sent = 0;
    while (sent < sizeof(networkLength)) {
        const ssize_t count = send(socket, lengthBytes + sent, sizeof(networkLength) - sent, MSG_NOSIGNAL);
        if (count <= 0) {
            return false;
        }
        sent += static_cast<size_t>(count);
    }

    sent = 0;
    while (sent < length) {
        const ssize_t count = send(socket, data + sent, length - sent, MSG_NOSIGNAL);
        if (count <= 0) {
            return false;
        }
        sent += static_cast<size_t>(count);
    }

    return true;
}

acre::Result CSocketIpcServer::sendMessage(IMessage *message) {
    if (message == nullptr) {
        return acre::Result::error;
    }

    m_sendQueue.push(message);
    return acre::Result::ok;
}

acre::Result CSocketIpcServer::handleMessage(unsigned char *data) {
    return handleMessage(data, std::strlen(reinterpret_cast<char *>(data)));
}

acre::Result CSocketIpcServer::handleMessage(unsigned char *data, const size_t length) {
    CTextMessage *message = new (std::nothrow) CTextMessage(reinterpret_cast<char *>(data), length);
    if (message == nullptr) {
        return acre::Result::error;
    }

    CEngine::getInstance()->getRpcEngine()->runProcedure(this, message);
    return acre::Result::ok;
}

void CSocketIpcServer::closeSocket(const int socket) {
    if (socket >= 0) {
        close(socket);
    }
}
