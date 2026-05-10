#pragma once

#include "IMessage.h"
#include "IServer.h"
#include "Lockable.h"
#include "Macros.h"
#include "Types.h"
#include "compat.h"

#include <atomic>
#include <string>
#include <thread>
#include <vector>

class CSocketIpcServer : public IServer, public CLockable {
public:
    CSocketIpcServer();
    ~CSocketIpcServer() final;

    acre::Result initialize(void) final;
    acre::Result shutdown(void) final;

    acre::Result sendMessage(IMessage *message) final;
    acre::Result handleMessage(unsigned char *data) final;
    acre::Result handleMessage(unsigned char *data, size_t length) final;
    acre::Result release(void) final { return acre::Result::ok; }

    void setConnected(const bool value) final { m_connected.store(value); }
    bool getConnected() const final { return m_connected.load(); }

    void setId(const acre::id_t value) final { m_id = value; }
    acre::id_t getId() const final { return m_id; }

private:
    void acceptLoop();
    void clientLoop(int clientSocket);
    bool readFrame(int socket, std::vector<unsigned char> &payload);
    bool writeFrame(int socket, const unsigned char *data, size_t length);
    void closeSocket(int socket);

    acre::id_t m_id;
    std::atomic_bool m_connected;
    std::atomic_bool m_shuttingDown;
    std::thread m_thread;
    int m_listenSocket;
    unsigned short m_port;
    Concurrency::concurrent_queue<IMessage *> m_sendQueue;
};
