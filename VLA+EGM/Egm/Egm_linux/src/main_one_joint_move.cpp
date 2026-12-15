#include <string>
#include <iostream>
#include <fstream>
#include <cstring> // добавляет функции для работы со строками и символами (как <string>.c_str())
#include "egm.pb.h" // сгенерировано с помощью Google protoc.exe
#include "logging_data.h"
#include "udp_server.h"
#include "platform_time.h" // переносимая метка времени вместо GetTickCount()
#include <chrono>
#include<tuple>
using namespace abb::egm;
using namespace std::chrono;

static int portNumber = 6510; //UDP порт
static unsigned int sequenceNumber = 0; // Номер отправленного сообщения
static double degrees = 0; // Траектория

// Сдвиг только J6 на 90° от стартовой позы
// Порядок суставов: J1, J2, J3, J4, J5, J6
static double startJoints[6] = {0, 0, 0, 0, 0, 0};
 static bool startSaved = false; // true, когда исходные углы уже запомнены

bool CreateSensorMessage(EgmSensor* pSensorMessage)
/*Создаёт структуру данных, которая отправляется в контроллер робота*/
{
    if (degrees >= 90.0) // цель: +90° по J6 от старта
    {
        return false;
    }
    degrees += 0.1; // шаг 0.1° за пакет, чтобы не было рывка

    EgmJoints* pJoints = new EgmJoints();
    for (int i = 0; i < 6; ++i)
    {
        double value = startJoints[i]; // по умолчанию — исходная позиция сустава
        if (i == 5)                    // индекс 5 = J6
        {
            value += degrees;          // J6 = старт + текущее смещение
        }
        pJoints->add_joints(value);    // добавляем угол в список
    }
        // задание опорных значений поля <planned> структуры данных EgmSensor;
        EgmPlanned* pPlanned = new EgmPlanned();
        pPlanned->set_allocated_joints(pJoints); //set_allocated_... — «забери указатель и владей им». 
        pSensorMessage->set_allocated_planned(pPlanned);


        EgmHeader* pHeader = new EgmHeader();
        pHeader->set_mtype(EgmHeader_MessageType_MSGTYPE_CORRECTION);
        pHeader->set_seqno(sequenceNumber++); // увеличивается для каждого сообщения, отправленного сервером
        pHeader->set_tm(now_ms());// временная метка, например для мониторинга задержек
        //std::cout << sizeof(EgmHeader) << std::endl;

        // передаёт заголовок в структуру данных SensorMessage
        pSensorMessage->set_allocated_header(pHeader);



        return true;
    }

int main(int argc, char *argv[]) 
{
    
    
    
    std::cout << "Specify the name for the Sensor log file: " << std::endl;
    //std::getline(std::cin, sensorLogName);
    
    
    //loggingData::addsFileExtension(sensorLogName, ".txt"); 
    
    // удаление существующих файлов с таким же именем в каталоге
    //std::remove(sensorLogName.c_str()); // c_str() превращает строку в *char
     
    
    // output stream to write data into files
    
    //std::ofstream sensorLog(sensorLogName, std::ios::app);
    
    // заголовки для файлов журнала
    
    //sensorLog << "MessageNumber" <<"\t"<<"Timestamp" << std::endl;
    
    // буферы для отправки и приёма сообщений
    std::string writeBuffer; // куда SerializeToString положит байты ответа
    char readBuffer[1400]; //куда recvfrom положит входящий пакет. 1400 байт — типичный безопасный размер для UDP
    std::tuple<char*, int> receivedData; // 	пара «указатель на буфер + число байт», которую принимает журнал
    //readBuffer.reserve(80);
    //writeBuffer.reserve(50);
    
    // создание объекта сокета
    UdpServer udpSocket(portNumber);
    
    // указатели на структуру данных EgmRobot
    EgmRobot *pRobotMessage = new EgmRobot();
    EgmSensor *pSensorMessage = new EgmSensor();
    // указатели на структуру данных EgmSensor
    int bytesReceived, bytesSent;
    bool running; // to determing whether the planned trajectory has been completed
    //int lostMessages = 0;
    WriteRobotLogFile  writeRobot; // поток 2
    //WriteSensorLogFile writeSensor; // thread 3
    //DisplayRobotMessageInTerminal printRobot; //thread 4
    while(true)
    {
        // приём сообщений
        bytesReceived = udpSocket.read(readBuffer);
        if (bytesReceived == -1)
        {
            std::cout << udpSocket.status() << std::endl;
            continue;
        }
        receivedData = std::make_tuple(readBuffer,bytesReceived);
        writeRobot.writeOut(receivedData);
        //printRobot.writeOut(receivedData);
        // Разбираем входящий пакет EgmRobot; без этого feedback пустой
        if (!pRobotMessage->ParseFromArray(readBuffer, bytesReceived))
        {
            std::cout << "Не удалось разобрать пакет робота" << std::endl;
            continue;
        }




        // Сохраняем стартовые углы один раз из первого пакета с суставами
        if (!startSaved && pRobotMessage->has_feedback() &&
            pRobotMessage->feedback().has_joints() &&
            pRobotMessage->feedback().joints().joints_size() == 6)
        {
            for (int i = 0; i < 6; ++i)
            {
                startJoints[i] = pRobotMessage->feedback().joints().joints(i);
            }
            startSaved = true;
            std::cout << "Стартовые углы сохранены" << std::endl;
        }
        if (!startSaved)
        {
            continue; // пока нет стартовых углов, команду не отправляем
        }


        




        
        // отправка сообщений
        running = CreateSensorMessage(pSensorMessage);
        if (running == false)
        {
            std::cout<<"EGM task finished!"<<std::endl;
            break;
        }
        //writeSensor.writeOut(pSensorMessage);

        //loggingData::WriteSensorLogFile(pSensorMessage, sensorLog);
        pSensorMessage->SerializeToString(&writeBuffer);
        bytesSent = udpSocket.write(writeBuffer);
        if (bytesSent == -1)
        {
            std::cout << udpSocket.status() << std::endl;
            break;
        }
        
        
    }
    
    // освобождение ресурсов
    delete pRobotMessage;
    delete pSensorMessage;
    //getchar();
    std::getchar();
    return 0;
    
}