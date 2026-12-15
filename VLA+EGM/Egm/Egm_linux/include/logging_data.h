#ifndef LOGGING_DATA_H
#define LOGGING_DATA_H

#include <iostream>
#include <fstream>
#include <string>
#include <cstring> 
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue> // очередь как буфер для хранения данных в потоке]
#include <tuple> // возможный параметр шаблона
#include <exception>
#include "egm.pb.h"

inline std::size_t numberOfCores = 8;// максимальное количество потоков на вашем компьютере
using namespace abb::egm;

template<typename T>
class LoggingData
{
    private:
        static std::size_t _count; // ограничивает количество потоков до 2*количества_ядер 
        LoggingData(const LoggingData&) = delete; // удалён конструктор копирования 
    protected:
        std::thread th1; // объект потока
        std::mutex mtx; // объект мьютекса
        std::condition_variable cv; // условная переменная для реализации ожидания потока
        std::queue<T> dataToWrite; // буфер для приёма данных потоком для обработки; когда не пуст — поток просыпается.
        bool ready = false; // указывает, что поток завершил работу (используется в деструкторе потока)
        void stop(); // эта функция используется деструктором объекта LoggingData
    public:
        LoggingData();
        ~LoggingData();
        void writeOut(T &); // принимает данные из main и добавляет их в очередь 
};

class WriteRobotLogFile : public LoggingData<std::tuple<char*, int>>
{
    private:
        std::ofstream _file; // объект для создания и дозаписи данных в выходной текстовый файл
        void _methodRunInThread(); // метод, где происходит форматирование и запись в файл 
        EgmRobot _robotMessage;
    public:
         WriteRobotLogFile();
        ~WriteRobotLogFile();
};
/*
class WriteSensorLogFile : public LoggingData<EgmRobot>
{
    private:
        std::ofstream _file; // object for creating and appending to the output file
        void _methodRunInThread(); // метод, где происходит форматирование и запись в файл 
    public:
         WriteSensorLogFile();
        ~WriteSensorLogFile();
};
*/
class DisplayRobotMessageInTerminal : public LoggingData<std::tuple<char*, int>>
{
    private:
        void _methodRunInThread(); // метод, где происходит форматирование и вывод в терминал
    public:
         DisplayRobotMessageInTerminal();
        ~DisplayRobotMessageInTerminal();
};
/*------------------------------------------------------*/
/* Initializing static variables and Method defenitions */
/*------------------------------------------------------*/
template<typename T>
std::size_t LoggingData<T>::_count = 0; // инициализация неконстантной статической переменной

template<typename T>
LoggingData<T>::LoggingData() 
{
  ++_count;
  if(_count==numberOfCores) throw std::runtime_error("The number of threads available on this machine has been exceeded");
  ready = true;
}

template<typename T>
LoggingData<T>::~LoggingData()
{
    --_count;
}

template<typename T>
void LoggingData<T>::stop()
{
    // выход из бесконечного цикла потока, используется в деструкторе
    std::lock_guard<std::mutex> lock(mtx); 
    ready = false;
    cv.notify_one(); 
}

template<typename T>
void LoggingData<T>::writeOut(T& data)
{
    std::lock_guard<std::mutex> lock(mtx); 
    dataToWrite.push(data); // доступ к члену данных объекта
    cv.notify_one(); // будит другой поток
}

WriteRobotLogFile::WriteRobotLogFile()
{
    std::string filename;
    std::cout << "Specify the name for the Robot log file: " << std::endl;
    getline(std::cin, filename);
    filename+=".txt";
    remove(filename.c_str());
    _file.open(filename, std::ios::app);
    _file<<"MessageNumber" <<"\t"<<"Timestamp" << std::endl; // headers for log file
    th1 = std::thread(&WriteRobotLogFile::_methodRunInThread, this); // ссылка на объект this должна передаваться явно, на самом деле она передаётся неявно для всех нестатических методов
    std::cout<<"OutputToFile thread started"<< std::endl;
}
WriteRobotLogFile::~WriteRobotLogFile()
{
    if (th1.joinable())
    {
        stop();
        th1.join();
        _file.close();
    }
    std::cout<<"OutputToFile thread stopped"<< std::endl;
}
void WriteRobotLogFile::_methodRunInThread() 
{
    for(;;)
    {
        std::unique_lock<std::mutex> lock(mtx);  // здесь используется unique_lock (в функции, которая работает в потоке)
        cv.wait(lock,[this](){return !ready  || !dataToWrite.empty();}); // используется лямбда-функция [](){}
        if(!dataToWrite.empty())
        {
            // desirialization of the received message from the robot
            _robotMessage.ParseFromArray(std::get<0>(dataToWrite.front()), std::get<1>(dataToWrite.front())); // accessing tuple elements
            _file << _robotMessage.header().seqno()<<"\t"<< _robotMessage.header().tm()<< std::endl; // writing robot data into a file
            dataToWrite.pop(); // delete front element from the queue
        }
        else if (!ready) // достигается только при вызове деструктора
        { 
            std::cout<<"File is ready" << std::endl;
            return;
        }
    }
    
}


#endif /* LOGGING_DATA_H */
