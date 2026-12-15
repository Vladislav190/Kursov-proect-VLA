#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#endif
#include <iostream>
#include <fstream>
#include <cstring> // добавляет функции для работы со строками и символами (как <string>.c_str())
#include <string>
#include "udp_server.h"

/* Возвращает код последней ошибки сокета: в Windows — WSAGetLastError(), в Linux — errno. */
static int lastSocketError()
{
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

inline void make_addr(sockaddr_in& _serverAddr, int portNumber)
{
    memset(&_serverAddr, sizeof(_serverAddr), 0);
    _serverAddr.sin_family = AF_INET;
    _serverAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    _serverAddr.sin_port = htons(portNumber);  
}

UdpServer::UdpServer(int portNumber) 
{
#ifdef _WIN32
    if (WSAStartup(MAKEWORD(2,2), &_wsaData) != 0) // инициализирует winsock.dll
	{
	    std::fprintf(stderr, "Could not open Windows connection.\n");
	    
	}
    else
    {
        std::cout << "The Winsok status: " << _wsaData.szSystemStatus << std::endl;
    }
#endif
    
    _sock = INVALID_SOCKET;
    _sock = socket(AF_INET,SOCK_DGRAM,0);
    if (_sock == INVALID_SOCKET)
    {
        std::cout << "Error at socket: "<< lastSocketError() << std::endl;
#ifdef _WIN32
        WSACleanup(); // завершает использование DLL Windows Sockets (освобождение ресурсов)
#endif
    }
    else
    {
        std::cout << "Socket is working!" << std::endl;
	}

    
    make_addr(_serverAddr, portNumber);
    _size = sizeof(_clientAddr);
    
    if (bind(_sock, (struct sockaddr *)&_serverAddr, sizeof(_serverAddr)) == SOCKET_ERROR)
    { 
        std::cout << "socket bind failure: " << lastSocketError() << std::endl;
#ifdef _WIN32
        closesocket(_sock);
        WSACleanup();
#else
        close(_sock);
#endif
    }
    else
    {
        std::cout << "Socket bind is successful!" << std::endl;
        std::cout <<"Ready to receive messages from the Robot." << std::endl;
    }
}

UdpServer::~UdpServer() // деструктор
{
#ifdef _WIN32
    closesocket(_sock);
    WSACleanup();
#else
    close(_sock);
#endif
}

int UdpServer::read(char* readBuffer)
{
    int bytesReceived = recvfrom(_sock, readBuffer, 1400, 0, (struct sockaddr *)&_clientAddr, &_size);
    if (bytesReceived == SOCKET_ERROR)
    {
        _status = "Could not receive datagram: " + std::to_string(lastSocketError());
        return -1;
    }
    return bytesReceived;
}



int UdpServer::write(std::string& writeBuffer)
{
    int bytesSent = sendto(_sock, writeBuffer.c_str(), writeBuffer.length(), 0, (struct sockaddr *)&_clientAddr, _size);
    if (bytesSent == SOCKET_ERROR)
    {
        _status = "Could not receive datagram." + std::to_string(lastSocketError());
        return -1;
    }
    return bytesSent;
}

std::string const& UdpServer::status() const // getter
{
    return _status;
}
