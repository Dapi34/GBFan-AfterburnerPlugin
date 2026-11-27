# GBFan - fan & temperature plugin for MSI Afterburner (GIGABYTE laptops)

**English** | [Русский](#русский)

![platform](https://img.shields.io/badge/platform-Windows%20x86-blue) ![license](https://img.shields.io/badge/license-MIT-green)

A small monitoring plugin for **MSI Afterburner / RivaTuner Statistics Server (RTSS)**
that shows **CPU / GPU temperatures and fan speeds on GIGABYTE laptops**, so you can see
them in Afterburner graphs and in the in-game On-Screen Display (OSD).

Values are read (read-only) through the `GB_WMIACPI_Get` WMI class in `root\wmi`.
Nothing is written to the hardware, fan control is not touched.

![In-game OSD example](docs/osd-example.png)

*In-game OSD on a GIGABYTE GAMING A16 3VH: temperature and fan speed per chip.*

## Features

| Data source          | WMI method    | Unit |
|----------------------|---------------|------|
| GB CPU temperature   | `getCpuTemp`  | °C   |
| GB GPU temperature   | `getGpuTemp1` | °C   |
| GB CPU fan           | `getRpm1`     | RPM  |
| GB GPU fan           | `getRpm2`     | RPM  |

- Sources are grouped per chip (CPU / GPU), so the OSD shows one line per chip. Group labels can be renamed in Afterburner ("Override group name").
- WMI is polled in a background thread every 2 seconds, Afterburner never waits on it.
- No installer, no extra runtime (static CRT), a single DLL.

## Requirements (to use it)

- A **GIGABYTE / AORUS / AERO laptop** that exposes the `GB_WMIACPI_Get` WMI class
  (see "Check your laptop" below, not every model has it)
- Windows 10 / 11
- **MSI Afterburner** + **RTSS** (RTSS is needed only for the in-game OSD)
- Afterburner must run **as administrator**, otherwise WMI returns nothing

## Install

1. Download `GBFan.dll` from the [Releases](../../releases) page (or build it yourself, see below).
2. Close MSI Afterburner completely.
3. Copy `GBFan.dll` to `...\MSI Afterburner\Plugins\Monitoring\`.
4. Start Afterburner **as administrator**
   (tip: shortcut properties -> Compatibility -> "Run this program as an administrator").
5. Open *Settings -> Monitoring*, tick the four `GB ...` sources and, for the in-game OSD,
   enable **Show in On-Screen Display** for each of them.

## Tested on

| Laptop | Status |
|---|---|
| GIGABYTE GAMING A16 3VH | Works (CPU/GPU temperature and both fans) |

Other GIGABYTE / AORUS / AERO models may or may not expose the same WMI class.
Run the PowerShell check below, and if it works on your model, please open an Issue
with your laptop model so it can be added to this table.

## Check your laptop

PowerShell (as administrator):

```powershell
Get-CimInstance -Namespace root\wmi -ClassName GB_WMIACPI_Get
```

If it returns an instance, the plugin should work. If the class is not found,
your model does not expose it and this plugin cannot help.

## Build from source

What you need:

| Requirement | Details |
|---|---|
| Visual Studio | 2022 or newer, workload **Desktop development with C++** (MSVC build tools for x64/x86 + Windows 10/11 SDK) |
| Platform | **Release | x86 (Win32)**. Afterburner is a 32-bit application, so the plugin must be 32-bit too |
| MSI Afterburner SDK headers | `MAHMSharedMemory.h` and `MSIAfterburnerMonitoringSourceDesc.h`. Not included in this repo, copy them into the `Include` folder (see `Include/README.txt`) |

Steps:

1. Get the SDK headers (see above) and put them into `Include\`.
2. Open `GBFan.vcxproj` in Visual Studio.
3. Select **Release** and **x86**.
4. If you use Visual Studio 2022, retarget the project (right-click the solution -> *Retarget*)
   or change `v145` to `v143` in `GBFan.vcxproj`.
5. Build. The result is `bin\GBFan.dll`.

## Troubleshooting

- **Afterburner crashes or the plugin is not listed**: make sure the DLL is 32-bit (x86)
  and located in `Plugins\Monitoring`.
- **Sources are listed but empty**: run Afterburner as administrator and check your laptop with the PowerShell command above.

## How it works

Afterburner plugins are native DLLs exporting `GetSourcesNum`, `GetSourceDesc`,
`GetSourceData` (and optionally `SetupSource`). A worker thread connects to
`root\wmi`, finds the `GB_WMIACPI_Get` instance and calls the read-only methods listed above,
caching the results for Afterburner.

## Disclaimer

Tested only on the author's laptop. Provided "as is", without warranty.
Not affiliated with GIGABYTE or MSI. Built with the MSI Afterburner plugin SDK by Unwinder (Guru3D).

## License

MIT, see [LICENSE](LICENSE). The MSI Afterburner SDK headers are not part of this repository
and are subject to their own terms.

---

<a name="русский"></a>
# GBFan - плагин температур и оборотов вентиляторов для MSI Afterburner (ноутбуки GIGABYTE)

[English](#gbfan---fan--temperature-plugin-for-msi-afterburner-gigabyte-laptops) | **Русский**

Небольшой плагин мониторинга для **MSI Afterburner / RivaTuner Statistics Server (RTSS)**,
который показывает **температуры CPU / GPU и обороты вентиляторов на ноутбуках GIGABYTE**
в графиках Afterburner и в игровом оверлее (OSD).

Значения только читаются через WMI-класс `GB_WMIACPI_Get` (пространство `root\wmi`).
В оборудование ничего не записывается, управление вентиляторами не затрагивается.

![Пример оверлея в игре](docs/osd-example.png)

*Оверлей в игре на GIGABYTE GAMING A16 3VH: температура и обороты по каждому чипу.*

## Возможности

| Источник             | WMI-метод     | Ед.  |
|----------------------|---------------|------|
| GB CPU temperature   | `getCpuTemp`  | °C   |
| GB GPU temperature   | `getGpuTemp1` | °C   |
| GB CPU fan           | `getRpm1`     | RPM  |
| GB GPU fan           | `getRpm2`     | RPM  |

- Источники сгруппированы по чипам (CPU / GPU), в оверлее получается по одной строке на чип. Подписи групп можно переименовать в Afterburner («Переопределить имя группы»).
- WMI опрашивается в фоновом потоке раз в 2 секунды, Afterburner его не ждёт.
- Без установщика и без дополнительных библиотек, один DLL-файл.

## Что нужно для использования

- Ноутбук **GIGABYTE / AORUS / AERO** с WMI-классом `GB_WMIACPI_Get`
  (см. «Проверка ноутбука» ниже, не у всех моделей он есть)
- Windows 10 / 11
- **MSI Afterburner** + **RTSS** (RTSS нужен только для оверлея в играх)
- Afterburner нужно запускать **от имени администратора**, иначе WMI ничего не вернёт

## Установка

1. Скачайте `GBFan.dll` на странице [Releases](../../releases) (или соберите сами, см. ниже).
2. Полностью закройте MSI Afterburner.
3. Скопируйте `GBFan.dll` в `...\MSI Afterburner\Plugins\Monitoring\`.
4. Запустите Afterburner **от имени администратора**
   (совет: свойства ярлыка -> Совместимость -> «Выполнять эту программу от имени администратора»).
5. «Настройки» -> «Мониторинг»: отметьте четыре источника `GB ...`, а для показа в играх
   включите **«Показывать в Оверлейном экранном дисплее»** у каждого.

## Проверено на

| Ноутбук | Статус |
|---|---|
| GIGABYTE GAMING A16 3VH | Работает (температуры CPU/GPU и оба вентилятора) |

Другие модели GIGABYTE / AORUS / AERO могут как иметь такой же WMI-класс, так и не иметь.
Выполните проверку командой PowerShell ниже, и если на вашей модели всё работает,
создайте Issue с названием ноутбука, чтобы добавить его в эту таблицу.

## Проверка ноутбука

PowerShell (от администратора):

```powershell
Get-CimInstance -Namespace root\wmi -ClassName GB_WMIACPI_Get
```

Если команда вернула экземпляр, плагин должен работать. Если класс не найден,
ваша модель его не поддерживает, и плагин не поможет.

## Сборка из исходников

Что нужно:

| Требование | Подробности |
|---|---|
| Visual Studio | 2022 или новее, нагрузка **«Разработка классических приложений на C++»** (средства сборки MSVC x64/x86 + Windows 10/11 SDK) |
| Платформа | **Release \| x86 (Win32)**. Afterburner 32-битный, поэтому плагин тоже должен быть 32-битным |
| Заголовки SDK MSI Afterburner | `MAHMSharedMemory.h` и `MSIAfterburnerMonitoringSourceDesc.h`. В репозитории их нет, скопируйте в папку `Include` (см. `Include/README.txt`) |

Шаги:

1. Возьмите заголовки SDK (см. выше) и положите в `Include\`.
2. Откройте `GBFan.vcxproj` в Visual Studio.
3. Выберите **Release** и **x86**.
4. Если у вас Visual Studio 2022, перенацельте проект (правая кнопка по решению -> «Перенацелить решение»)
   или замените `v145` на `v143` в `GBFan.vcxproj`.
5. «Сборка» -> «Собрать решение». Результат: `bin\GBFan.dll`.

## Если что-то не работает

- **Afterburner падает или плагина нет в списке**: проверьте, что DLL 32-битная (x86)
  и лежит в `Plugins\Monitoring`.
- **Источники есть, но значения пустые**: запустите Afterburner от администратора и проверьте ноутбук командой PowerShell выше.

## Как это работает

Плагины Afterburner это нативные DLL с экспортами `GetSourcesNum`, `GetSourceDesc`,
`GetSourceData` (и необязательным `SetupSource`). Фоновый поток подключается к `root\wmi`,
находит экземпляр `GB_WMIACPI_Get`, вызывает перечисленные выше методы только для чтения
и кэширует результат для Afterburner.

## Отказ от ответственности

Проверено только на ноутбуке автора. Предоставляется «как есть», без гарантий.
Проект не связан с GIGABYTE и MSI. Использует SDK плагинов MSI Afterburner от Unwinder (Guru3D).

## Лицензия

MIT, см. [LICENSE](LICENSE). Заголовки SDK MSI Afterburner не входят в репозиторий
и подпадают под собственные условия.
