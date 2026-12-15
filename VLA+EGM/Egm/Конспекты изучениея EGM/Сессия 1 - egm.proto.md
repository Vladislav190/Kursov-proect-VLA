# Сессия 1. `egm.proto` — словарь протокола EGM

Дата: 27.11.2026.
Источник: `VLA+EGM\Egm\Egm\egm.proto` (186 строк), прочитан полностью.
Цель сессии: понимать, какие сообщения ходят между контроллером и ПК, в каких единицах и какие поля нужны для движения по `Z`.

## 1. Что это за файл

`.proto` — только описание формата данных, логики в нём нет. По нему `protoc` генерирует `egm.pb.h` и `egm.pb.cc`: классы C++ с методами `set_...()`, `has_...()`, `SerializeToString()`, `ParseFromArray()`.

```proto
syntax = "proto2";
package abb.egm;
```

`proto2`, а не `proto3`: есть `required` и `optional`. Если не заполнено `required`-поле, сообщение считается неинициализированным.

## 2. Два главных сообщения и направления

| Сообщение | Направление | Роль |
|---|---|---|
| `EgmRobot` | контроллер → ПК | данные о состоянии робота |
| `EgmSensor` | ПК → контроллер | команда от внешней программы |

Запоминалка: **Robot** — от робота, **Sensor** — от «датчика», то есть от нашей программы.

Ключевой факт: **в `EgmSensor` поля `feedBack` нет вообще.** Измеренную позу нельзя «положить на сторону ПК» — она приходит только внутри `EgmRobot.feedBack`.

## 3. Состав сообщений

```proto
message EgmRobot {
    optional EgmHeader             header = 1;
    optional EgmFeedBack           feedBack = 2;   // измеренная поза
    optional EgmPlanned            planned = 3;    // опорная поза контроллера
    optional EgmMotorState         motorState = 4;
    optional EgmMCIState           mciState = 5;
    optional bool                  mciConvergenceMet = 6;
    optional EgmTestSignals        testSignals = 7;
    optional EgmRapidCtrlExecState rapidExecState = 8;
    optional EgmMeasuredForce      measuredForce = 9;
    optional double                utilizationRate = 10;
}

message EgmSensor {
    optional EgmHeader   header = 1;
    optional EgmPlanned  planned = 2;   // куда двигаться
    optional EgmSpeedRef speedRef = 3;  // необязательное упреждение по скорости
}
```

## 4. Заголовок `EgmHeader`

```proto
optional uint32 seqno = 1;  // порядковый номер, для поиска потерь
optional uint32 tm = 2;     // метка времени контроллера, мс
optional MessageType mtype = 3 [default = MSGTYPE_UNDEFINED];
```

Типы (`mtype`):

| Значение | Имя | Кто отправляет |
|---|---|---|
| 0 | `MSGTYPE_UNDEFINED` | тип не указан — не использовать |
| 1 | `MSGTYPE_COMMAND` | зарезервировано |
| 2 | `MSGTYPE_DATA` | только контроллер |
| 3 | `MSGTYPE_CORRECTION` | сенсор, позиционное руководство |
| 4 | `MSGTYPE_PATH_CORRECTION` | сенсор, коррекция траектории |

**Вывод:** наша программа обязана ставить `MSGTYPE_CORRECTION`. Подтверждение — `main_one_joint_move.cpp:43`.

`seqno` и `tm` в ответе — **свои**, а не копия полей контроллера: `set_seqno(sequenceNumber++)` и `set_tm(GetTickCount())` (`main_one_joint_move.cpp:44–45`). Так каждая сторона нумерует и метит собственные отправления; сравнивая номера и метки, можно обнаружить потери пакетов и задержки. Копирование чужого `seqno` уничтожило бы эту возможность.

## 5. Единицы измерения — критично для `Z`

| Поле | Единица |
|---|---|
| `EgmJoints.joints` | градусы |
| `EgmCartesian.x/y/z` | мм |
| `EgmEuler.x/y/z` | градусы |
| `EgmClock.sec/usec` | с / мкс от 01.01.1970 |

По числу единицу не видно: `z = 20` — это 20 мм, а не 20° и не 20 м. Ошибка в единицах не ловится компилятором: получится либо незаметное движение, либо рывок, который EGM остановит по `MaxSpeedDeviation` из `EGMActJoint`.

`EgmPose` (строка 59) — поза **относительно кадра коррекции**, заданного `EGMActPose`. Если заполнены и `orient`, и `euler`, приоритет у `euler`.

## 6. `planned` против `feedBack`

Структура одна и та же (`EgmJoints` + `EgmPose` + `EgmJoints externalJoints` + `EgmClock time`), смысл разный:

| Поле | Смысл |
|---|---|
| `EgmRobot.planned` | опорная поза, которую задал контроллер |
| `EgmRobot.feedBack` | фактически измеренная поза |
| `EgmSensor.planned` | наша команда «куда двигаться» |

Почему тип один: `EgmPlanned` — универсальный контейнер, роль задаёт сообщение, в котором он лежит.

Практическая ценность: разница `planned` и `feedBack` в одном пакете — это ошибка слежения. `feedBack` доказывает достижение цели, `planned` показывает, куда контроллер стремится.

## 7. Диагностические поля

| Поле | Что показывает |
|---|---|
| `motorState` | `MOTORS_ON` / `MOTORS_OFF` |
| `mciState` | состояние EGM-сессии: `MCI_STOPPED` / `MCI_RUNNING` / `MCI_ERROR` |
| `mciConvergenceMet` | робот вошёл в допуск, заданный в RAPID (`egm_condition := [-0.1, 0.1]`) |
| `rapidExecState` | выполняется ли RAPID-программа: `RAPID_RUNNING` / `RAPID_STOPPED` |

Зачем писать в журнал: без них три разных исхода выглядят одинаково — «пакеты шли, а робот не двигался».

| Что в журнале | Диагноз |
|---|---|
| `mciState = MCI_STOPPED`, `rapidExecState = RAPID_STOPPED` | RAPID не запущена, команды уходят в никуда |
| `motorState = MOTORS_OFF` | программа идёт, моторы выключены |
| `mciConvergenceMet = 0`, `feedBack` отстаёт | робот едет, но не успевает за командой |
| `mciState = MCI_ERROR` | сессия порвана (таймаут, неверный адрес) |

## 8. Ошибки, допущенные в сессии (для повторения)

| Вопрос | Ответ студента | Правильно |
|---|---|---|
| Где измеренная поза | «EGMSENSOR — ПК» | в `EgmRobot.feedBack`; в `EgmSensor` такого поля нет |
| Единицы `joints` / `cartesian` / `euler` | градусы / мм / градусы | верно |
| Что доказывает достижение цели | `feedBack` | верно |
| `mtype` нашей команды | `0` (`UNDEFINED`) | `3` (`MSGTYPE_CORRECTION`) |

## 9. Что осталось непонятным / следующая сессия

- Не разобраны до конца `EgmSpeedRef` и `EgmTestSignals`, `EgmMeasuredForce`, `utilizationRate` — по мере задач.
- `EgmSensorPathCorr` и `EgmPathCorr` — отдельный режим коррекции траектории, для `Z` не нужен.
- Следующая сессия: `src\main_one_joint_move.cpp` (143 строки) — главный цикл, формирование `EgmSensor`, текущая траектория J5.
