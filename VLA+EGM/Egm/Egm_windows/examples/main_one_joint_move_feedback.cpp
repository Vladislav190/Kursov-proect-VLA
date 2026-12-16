#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "egm.pb.h"
#include "udp_server.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

using namespace abb::egm;

static int portNumber = 6510;
static unsigned int sequenceNumber = 0;
static double degrees = 0;

bool CreateSensorMessage(EgmSensor* pSensorMessage)
/*Создаёт ту же структуру команды, что и текущий main_one_joint_move.cpp*/
{
    if (degrees <= 80)
    {
        EgmJoints* pJoints = new EgmJoints();

        degrees += 0.1;
        pJoints->add_joints(0);
        pJoints->add_joints(0);
        pJoints->add_joints(0);
        pJoints->add_joints(0);
        pJoints->add_joints(0);
        pJoints->add_joints(0);

        EgmPlanned* pPlanned = new EgmPlanned();
        pPlanned->set_allocated_joints(pJoints);
        pSensorMessage->set_allocated_planned(pPlanned);
    }
    else
    {
        return false;
    }

    EgmHeader* pHeader = new EgmHeader();
    pHeader->set_mtype(EgmHeader_MessageType_MSGTYPE_CORRECTION);
    pHeader->set_seqno(sequenceNumber++);
    pHeader->set_tm(GetTickCount());
    pSensorMessage->set_allocated_header(pHeader);

    return true;
}

/* ===== ДОБАВЛЕНО: вспомогательная запись значения или NA в строку журнала ===== */
template<typename T>
void WriteLogField(std::ostringstream& row, bool available, const T& value)
{
    if (available)
    {
        row << value;
    }
    else
    {
        row << "NA";
    }
    row << '\t';
}

/* ===== ДОБАВЛЕНО: формирование строки журнала из обратной связи контроллера ===== */
std::string MakeRobotLogRow(const EgmRobot& robotMessage, bool parseOk)
{
    std::ostringstream row;
    row << std::setprecision(10);
    row << (parseOk ? "OK" : "PARSE_ERROR") << '\t';

    const bool hasHeader = parseOk && robotMessage.has_header();
    const EgmHeader& header = robotMessage.header();
    WriteLogField(row, hasHeader && header.has_seqno(), header.seqno());
    WriteLogField(row, hasHeader && header.has_tm(), header.tm());

    const bool hasFeedback = parseOk && robotMessage.has_feedback();
    const EgmFeedBack& feedback = robotMessage.feedback();

    const bool hasJoints = hasFeedback && feedback.has_joints();
    const EgmJoints& joints = feedback.joints();
    for (int i = 0; i < 6; ++i)
    {
        const bool hasJoint = hasJoints && i < joints.joints_size();
        const double jointValue = hasJoint ? joints.joints(i) : 0.0;
        WriteLogField(row, hasJoint, jointValue);
    }

    const bool hasCartesian = hasFeedback && feedback.has_cartesian();
    const EgmPose& pose = feedback.cartesian();
    const bool hasPosition = hasCartesian && pose.has_pos();
    const EgmCartesian& position = pose.pos();
    WriteLogField(row, hasPosition, position.x());
    WriteLogField(row, hasPosition, position.y());
    WriteLogField(row, hasPosition, position.z());

    const bool hasEuler = hasCartesian && pose.has_euler();
    const EgmEuler& euler = pose.euler();
    WriteLogField(row, hasEuler, euler.x());
    WriteLogField(row, hasEuler, euler.y());
    WriteLogField(row, hasEuler, euler.z());

    const bool hasQuaternion = hasCartesian && pose.has_orient();
    const EgmQuaternion& orient = pose.orient();
    WriteLogField(row, hasQuaternion, orient.u0());
    WriteLogField(row, hasQuaternion, orient.u1());
    WriteLogField(row, hasQuaternion, orient.u2());
    WriteLogField(row, hasQuaternion, orient.u3());

    const bool hasMotorState = parseOk && robotMessage.has_motorstate();
    const bool hasMciState = parseOk && robotMessage.has_mcistate();
    const bool hasRapidState = parseOk && robotMessage.has_rapidexecstate();
    const bool hasConvergence = parseOk && robotMessage.has_mciconvergencemet();
    const bool hasUtilization = parseOk && robotMessage.has_utilizationrate();

    WriteLogField(row, hasMotorState,
                  hasMotorState ? static_cast<int>(robotMessage.motorstate().state()) : 0);
    WriteLogField(row, hasMciState,
                  hasMciState ? static_cast<int>(robotMessage.mcistate().state()) : 0);
    WriteLogField(row, hasRapidState,
                  hasRapidState ? static_cast<int>(robotMessage.rapidexecstate().state()) : 0);
    WriteLogField(row, hasConvergence,
                  hasConvergence ? (robotMessage.mciconvergencemet() ? 1 : 0) : 0);
    WriteLogField(row, hasUtilization,
                  hasUtilization ? robotMessage.utilizationrate() : 0.0);

    return row.str();
}

int main(int argc, char* argv[])
{
    /* ===== ДОБАВЛЕНО: запрос нового имени журнала без удаления старых файлов ===== */
    std::string logFileName;
    std::cout << "Enter a new robot log filename (without .tsv): " << std::endl;
    if (!std::getline(std::cin, logFileName) || logFileName.empty())
    {
        std::cout << "A log filename is required." << std::endl;
        return 1;
    }
    logFileName += ".tsv";

    std::ifstream existingLog(logFileName.c_str());
    if (existingLog.good())
    {
        std::cout << "Log file already exists; choose a different name." << std::endl;
        return 1;
    }
    existingLog.close();

    std::ofstream logHeader(logFileName.c_str(), std::ios::out);
    if (!logHeader)
    {
        std::cout << "Could not create the log file." << std::endl;
        return 1;
    }
    logHeader
        << "parseStatus\tseqno\ttm"
        << "\tJ1\tJ2\tJ3\tJ4\tJ5\tJ6"
        << "\tX_mm\tY_mm\tZ_mm"
        << "\tEulerX_deg\tEulerY_deg\tEulerZ_deg"
        << "\tQ_u0\tQ_u1\tQ_u2\tQ_u3"
        << "\tmotorState\tmciState\trapidExecState"
        << "\tmciConvergenceMet\tutilizationRate\n";
    logHeader.close();
    /* ===== КОНЕЦ ДОБАВЛЕННОГО БЛОКА ===== */

    std::string writeBuffer;
    char readBuffer[1400];
    UdpServer udpSocket(portNumber);

    EgmRobot* pRobotMessage = new EgmRobot();
    EgmSensor* pSensorMessage = new EgmSensor();
    int bytesReceived = 0;
    int bytesSent = 0;
    bool running = false;

    /* ===== ДОБАВЛЕНО: строки обратной связи копируются в память и пишутся после цикла ===== */
    std::vector<std::string> robotLogRows;
    robotLogRows.reserve(1024);
    /* ===== КОНЕЦ ДОБАВЛЕННОГО БЛОКА ===== */

    while (true)
    {
        bytesReceived = udpSocket.read(readBuffer);
        if (bytesReceived == -1)
        {
            std::cout << udpSocket.status() << std::endl;
            continue;
        }

        /* ===== ДОБАВЛЕНО: разбираем EgmRobot и сохраняем фактические данные положения ===== */
        const bool parseOk = pRobotMessage->ParseFromArray(readBuffer, bytesReceived);
        robotLogRows.push_back(MakeRobotLogRow(*pRobotMessage, parseOk));
        if (!parseOk)
        {
            std::cout << "Could not parse an incoming EgmRobot packet; it will be logged." << std::endl;
        }
        /* ===== КОНЕЦ ДОБАВЛЕННОГО БЛОКА ===== */

        // Логика команды оставлена такой же, как в текущем main_one_joint_move.cpp.
        running = CreateSensorMessage(pSensorMessage);
        if (!running)
        {
            std::cout << "EGM task finished!" << std::endl;
            break;
        }

        if (!pSensorMessage->SerializeToString(&writeBuffer))
        {
            std::cout << "Could not serialize the outgoing EgmSensor message." << std::endl;
            break;
        }

        bytesSent = udpSocket.write(writeBuffer);
        if (bytesSent == -1)
        {
            std::cout << udpSocket.status() << std::endl;
            break;
        }
    }

    delete pRobotMessage;
    delete pSensorMessage;

    /* ===== ДОБАВЛЕНО: сохраняем собранный журнал после завершения обмена ===== */
    std::ofstream logFile(logFileName.c_str(), std::ios::out | std::ios::app);
    if (!logFile)
    {
        std::cout << "Could not append robot feedback rows to the log file." << std::endl;
        return 1;
    }
    for (const std::string& row : robotLogRows)
    {
        logFile << row << '\n';
    }
    logFile.close();
    std::cout << "Robot feedback log saved to: " << logFileName << std::endl;
    /* ===== КОНЕЦ ДОБАВЛЕННОГО БЛОКА ===== */

    std::getchar();
    return 0;
}
