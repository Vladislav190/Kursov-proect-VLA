//ИЗМЕНЕН!!!!!!
//Показать компилятору, где лежат сетевые типы каждой ОС


#ifndef UDP_SERVER_H
#define UDP_SERVER_H

#include <string>

/* Платформенные заголовки: Windows — winsock, Linux — POSIX-сокеты. */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
using SOCKET = int;                     // на Linux дескриптор сокета — просто int
#ifndef INVALID_SOCKET
#define INVALID_SOCKET (-1)
#endif
#ifndef SOCKET_ERROR
#define SOCKET_ERROR (-1)
#endif
#endif

class UdpServer
{
private:
#ifdef _WIN32
    WSADATA _wsaData;                   // нужен только для WSAStartup/WSACleanup
#endif
    SOCKET _sock;
    sockaddr_in _serverAddr, _clientAddr;
    std::string _status;
#ifdef _WIN32
    int _size;                          // recvfrom/sendto в Windows принимают int*
#else
    socklen_t _size;                    // в POSIX — socklen_t*
#endif

public:
    UdpServer(int portNumber);
    ~UdpServer();
    int read(char* readBuffer);
    int write(std::string& writeBuffer); 
    std::string const& status() const; 
    
    // запрет копирования объекта, содержащего сокет.
    UdpServer(const UdpServer&) = delete;
    void operator=(const UdpServer&) = delete;
};

#endif /* UDP_SERVER_H */
