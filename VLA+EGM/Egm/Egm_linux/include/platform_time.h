#ifndef PLATFORM_TIME_H
#define PLATFORM_TIME_H

/* Единая функция метки времени в миллисекундах для Windows и Linux.
   Нужна потому, что GetTickCount() есть только в Windows, а поле tm в EGM-сообщении
   должно заполняться на обеих платформах одинаково. */
#ifdef _WIN32
#include <windows.h>

inline unsigned long now_ms()
{
    return GetTickCount();              // монотонные миллисекунды с момента старта Windows
}
#else
#include <chrono>

inline unsigned long now_ms()
{
    using namespace std::chrono;
    return static_cast<unsigned long>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}
#endif

#endif /* PLATFORM_TIME_H */
