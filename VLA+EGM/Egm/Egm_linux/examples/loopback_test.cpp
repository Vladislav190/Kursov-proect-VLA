/* Offline-проверка Linux-порта без RobotStudio.
   Программа изображает контроллер: отправляет EgmRobot на 127.0.0.1:6510
   и проверяет, что клиент ответил корректным EgmSensor.
   Запускать при уже работающем one_joint_move (или one_joint_move_feedback). */

#include <cstdio>
#include <cstring>
#include <string>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/time.h>

#include "egm.pb.h"

using namespace abb::egm;

static const int kPort = 6510;        // порт, который слушает клиент
static const int kPackets = 3;        // сколько пакетов достаточно для проверки

int main()
{
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0)
    {
        std::perror("socket");
        return 1;
    }

    // Ожидание ответа не дольше 2 секунд, чтобы тест не завис без клиента.
    timeval timeout;
    timeout.tv_sec = 2;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    sockaddr_in target;
    std::memset(&target, 0, sizeof(target));
    target.sin_family = AF_INET;
    target.sin_port = htons(kPort);
    inet_pton(AF_INET, "127.0.0.1", &target.sin_addr);

    int failures = 0;

    for (int i = 0; i < kPackets; ++i)
    {
        // Формируем сообщение, как это делает контроллер: header + feedBack.joints.
        EgmRobot robot;
        robot.mutable_header()->set_seqno(static_cast<unsigned int>(i));
        robot.mutable_header()->set_tm(1000u + static_cast<unsigned int>(i));
        robot.mutable_header()->set_mtype(EgmHeader_MessageType_MSGTYPE_DATA);

        EgmJoints* joints = robot.mutable_feedback()->mutable_joints();
        for (int j = 0; j < 6; ++j)
        {
            joints->add_joints(10.0 * (j + 1)); // условные измеренные значения
        }

        std::string request;
        if (!robot.SerializeToString(&request))
        {
            std::printf("[%d] FAIL: не удалось сериализовать EgmRobot\n", i);
            ++failures;
            continue;
        }

        if (sendto(sock, request.data(), request.size(), 0,
                   reinterpret_cast<sockaddr*>(&target), sizeof(target)) < 0)
        {
            std::perror("sendto");
            ++failures;
            continue;
        }

        char reply[1400];
        const ssize_t received = recvfrom(sock, reply, sizeof(reply), 0, nullptr, nullptr);
        if (received <= 0)
        {
            std::printf("[%d] FAIL: ответ не получен (клиент не запущен или другой порт)\n", i);
            ++failures;
            continue;
        }

        EgmSensor sensor;
        if (!sensor.ParseFromArray(reply, static_cast<int>(received)))
        {
            std::printf("[%d] FAIL: ответ не разбирается как EgmSensor (%zd байт)\n", i, received);
            ++failures;
            continue;
        }

        if (!sensor.has_header())
        {
            std::printf("[%d] FAIL: в ответе нет header\n", i);
            ++failures;
            continue;
        }

        const EgmHeader& header = sensor.header();
        if (header.mtype() != EgmHeader_MessageType_MSGTYPE_CORRECTION)
        {
            std::printf("[%d] FAIL: mtype=%d, ожидался MSGTYPE_CORRECTION(3)\n",
                        i, static_cast<int>(header.mtype()));
            ++failures;
            continue;
        }

        if (!header.has_seqno())
        {
            std::printf("[%d] FAIL: в header нет seqno\n", i);
            ++failures;
            continue;
        }

        if (!sensor.has_planned() || !sensor.planned().has_joints() ||
            sensor.planned().joints().joints_size() != 6)
        {
            std::printf("[%d] FAIL: planned.joints должен содержать 6 значений\n", i);
            ++failures;
            continue;
        }

        std::printf("[%d] OK: seqno=%u tm=%u, joints=%d, размер ответа %zd байт\n",
                    i, header.seqno(), header.tm(),
                    sensor.planned().joints().joints_size(), received);
    }

    close(sock);

    if (failures == 0)
    {
        std::printf("ИТОГ: все %d обменов успешны\n", kPackets);
        return 0;
    }

    std::printf("ИТОГ: ошибок %d из %d\n", failures, kPackets);
    return 1;
}
