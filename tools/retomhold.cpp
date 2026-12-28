// Ручной инструмент для живых проверок DUT: держит RETOM в одном состоянии заданное число
// секунд, пока что-то другое (avm-tester/tools/kiv_*) читает модуль по своим протоколам.
// Печатает "APPLY ..." сразу после apply(), чтобы вызывающий процесс мог дождаться именно
// этого момента, а не гадать с фиксированной задержкой.
//   retomhold <port> <seconds> [UA UB UC IA IB IC phiA phiB phiC freq uPhiA uPhiB uPhiC]
//   ... uPhiA uPhiB uPhiC dCpct dTgdPct periodSec -- optional "wobble": slowly modulate each phase's
//        current (C = I/(U*w), so dCpct is the +-amplitude of C in %) and tg_d (+-dTgdPct, in
//        percentage points) sinusoidally around the given values, one full cycle per periodSec,
//        phases of the three modulations offset by 120 deg. Re-applies every kWobbleStepSec.
//   retomhold <port> check   -- one-shot voltage-output pre-flight check, see below
//   retomhold <port> outcontact <number> <0|1> <seconds>  -- hold a discrete OUTPUT contact
//        closed(1)/open(0) for <seconds>, then reset it open before disconnecting. For driving
//        a DUT's own discrete input (e.g. AVM-KIV's DI24) from RETOM while something else reads
//        the DUT over its own protocols meanwhile -- same "hold while another process reads"
//        shape as the analog mode above, just for RetomDriver::setOutContact() instead of
//        apply(). Added for Suite S5 (avm-tester), the transformer-off/DI24 discrete path.
//   retomhold <port> incontacts  -- one-shot read of RetomDriver::readInputContacts()'s bitmask,
//        printed both raw and bit-by-bit. For reading back a DUT's own relay outputs wired into
//        RETOM's input contacts (see avm-tester's kiv-testing/stand.yml, discrete_wiring section,
//        for this bench's specific relay-to-contact-number mapping).
//   RETOMHOLD_OUTCONTACT=<number>:<0|1> (env var, any mode above the two one-shot ones) -- set a
//        discrete OUTPUT contact for the SAME held duration as whatever analog signal this call
//        is also applying, reset open before disconnecting. An env var rather than another
//        positional arg, and deliberately part of the SAME process/hold as the analog signal,
//        not a separate outcontact call -- RETOM's port lock means a separate call would force
//        this one's analog signal off first, breaking an armed condition a caller (Suite S5's
//        DI24 cases) needs to stay live while the discrete contact is toggled.
//   RETOMHOLD_READ_INCONTACTS=1 (env var, the plain analog-hold mode only) -- periodically (every
//        2s) print the SAME "INCONTACTS raw=0x.." line the one-shot `incontacts` mode prints,
//        for the SAME held duration as the analog signal. Same reasoning as OUTCONTACT above, the
//        other direction: a caller needs to read the DUT's own relay *inputs* into RETOM while an
//        armed analog condition stays live, and a separate `incontacts` call would otherwise be
//        refused outright by the port lock (confirmed live, avm-tester Suite S8's kiv_s8_lowu_test
//        -- "port already held by another retomhold"). Periodic, not one-shot-after-apply, because
//        the DUT's own reaction to a signal step (and whatever it drives through this same digital
//        path) needs real settle time, not just the signal itself being applied.
//   RETOMHOLD_STDIN_CONTROL=1 (env var, the plain analog-hold mode only) -- read lines from stdin
//        for the whole held duration, each re-applying a NEW signal on the SAME connection without
//        ever disconnecting: "APPLY u0 u1 u2 i0 i1 i2 phiRel0 phiRel1 phiRel2 freq" (phiRel is
//        relative to each phase's own uPhi, same convention as the initial CLI apply; uPhi itself
//        stays fixed at whatever the initial apply used). Added because the alternative --
//        several separate retomhold invocations in sequence -- has a real gap between one
//        process disconnecting and the next connecting, during which RETOM's output is
//        genuinely off; a bare incontacts/alarm-state read taken in that gap is indistinguishable
//        from a real stuck/latched state (confirmed live, avm-tester Suite S8's hardware-relay-
//        latching investigation: NotU/NotI/LowU all read 1 on every phase simply because nothing
//        was being driven at that instant, not because of any genuine fault). One continuous hold
//        with mid-hold signal changes removes that gap entirely. Lines are read on a background
//        thread and applied from the main loop's existing per-second tick, so this needs no other
//        structural change. Each successful apply prints "APPLIED ..." (distinct from the initial
//        "APPLY" line) so the caller can wait for exactly that moment instead of guessing a delay.
// Без сигнальных аргументов подключается и включается, но ничего не подаёт -- нулевое
// состояние. uPhi по умолчанию 0/-120/-240.
//
// phiA/phiB/phiC -- угол КАЖДОЙ фазы тока ОТНОСИТЕЛЬНО СВОЕГО ЖЕ напряжения
// (т.е. относительно uPhi той же фазы), не абсолютный фазовый угол. Это
// единственное безопасное значение по умолчанию: если задать одно и то же
// "абсолютное" значение для всех трёх фаз при разнесённых uPhi (симметричная
// трёхфазная сеть), все три токовых фазора схлопнутся в одно направление
// вместо разнесения на 120° -- RetomSignalSet.phi сама по себе абсолютна,
// схлопывание тока происходит незаметно (величины на выходе РЕТОМ и на входах
// ДУТ остаются верными), но ломает всё, что физически зависит от взаимного
// разнесения токов по фазе: расчёт небаланса токов (Iunb), симметричные
// составляющие и т.п. -- найдено вживую 10 октября 2026 (см.
// avm-tester/ai/DECISIONS.md, "A bench-side bug, not a DUT one"): тест на
// Iunb с тем же числом для phiA/phiB/phiC давал ~318% вместо документированных
// 20% именно по этой причине, ток был полностью верным по амплитуде, но три
// фазных тока совпадали по направлению. Эта программа теперь всегда
// складывает phi[k] с uPhi[k] сама -- вызывающему достаточно указать один и
// тот же угол (например, 89,8281°) для всех трёх фаз, если нужен одинаковый
// cosφ на каждой фазе, не вычисляя абсолютные углы вручную.
//
// ИСКЛЮЧИТЕЛЬНЫЙ ДОСТУП К ПОРТУ (добавлено 19 октября 2026, avm-tester):
// до этой правки ничто не мешало двум запускам retomhold на один порт работать
// одновременно -- ни один из них не получал чистой ошибки "порт занят", но оба
// вместе создавали непредсказуемое поведение устройства (перепутанные кадры,
// неверный ответ на команды вроде Sbg), которое выглядит как сбой самого ДУТа
// или даже РЕТОМа, а на деле -- забытый фоновый процесс держит порт. Поймано
// живьём: ручная диагностика оставила retomhold в фоне на 100с, а следующий
// вызов из автоматического теста получил Sbg: Error response без видимой
// причины -- `pgrep -af retomhold` нашёл висящий процесс, kill сразу всё
// починил. Теперь: эксклюзивная блокировка файла `/tmp/retomhold-<port>.lock`
// (flock, неблокирующая) берётся до открытия самого порта -- если занято,
// программа сразу и понятно говорит, каким PID, вместо того чтобы дать второй
// процесс тихо мешать первому.
//
// GRACEFUL SIGTERM (добавлено туда же): раньше единственный способ прервать
// retomhold раньше заданного времени -- kill -9, который пропускает
// driver.off()/disconnect() и может оставить РЕТОМ посреди выдачи. Теперь
// обычный `kill` (SIGTERM) или Ctrl-C (SIGINT) прерывают ожидание и всё равно
// проходят через штатное выключение перед выходом.
//
// РЕЖИМ "check" (добавлено туда же): `retomhold <port> check` -- однократная
// предполётная проверка (RetomDriver::verifyVoltageOutput()): подаёт реальный
// тестовый сигнал по фазе A, ждёт установления, проверяет, что напряжение на
// клеммах действительно есть, и печатает чёткий PASS/FAIL вместо того, чтобы
// предоставлять это диагностировать вручную через Энергомонитор каждый раз.
// Мотивировано тем же сбоем, что и остальные правки в этом файле: втроём за
// одну неделю (15/16/19 октября 2026) найден живой, воспроизводимый отказ
// каскада напряжения РЕТОМ (ток и частота в норме, напряжения на клеммах
// нет), каждый раз требовавший ручной диагностики Энергомонитором, прежде
// чем стало ясно, что дело не в ДУТе и не в тестовом инструменте.
#include "libavm-retom/driver.h"
#include <sys/file.h>

#include <QCoreApplication>
#include <QThread>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <iostream>
#include <mutex>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>

namespace
{
volatile sig_atomic_t g_stopRequested = 0;

void handleStopSignal(int)
{
    g_stopRequested = 1;
}

// RETOMHOLD_STDIN_CONTROL=1 support: a background thread does the
// blocking std::getline() reads so the main per-second tick (which also
// handles SIGTERM/SIGINT promptly) never blocks on stdin. Lines land in
// this queue; the main loop drains it once per tick.
std::mutex g_stdinMutex;
std::queue<std::string> g_stdinLines;

void stdinReaderThread()
{
    std::string line;
    while (std::getline(std::cin, line))
    {
        std::lock_guard<std::mutex> lock(g_stdinMutex);
        g_stdinLines.push(line);
    }
}

/// Parses "APPLY u0 u1 u2 i0 i1 i2 phiRel0 phiRel1 phiRel2 freq" (the same
/// field order/convention as the initial CLI apply, uPhi held fixed from
/// outside). Returns false (and leaves out untouched) if the line isn't a
/// well-formed APPLY line, so the caller can skip anything else without
/// treating it as fatal.
bool parseApplyLine(const std::string &line, const double uPhi[3], retom::RetomSignalSet &out)
{
    std::istringstream iss(line);
    std::string tag;
    iss >> tag;
    if (tag != "APPLY")
        return false;
    double u[3], i[3], phiRel[3], freq;
    if (!(iss >> u[0] >> u[1] >> u[2] >> i[0] >> i[1] >> i[2] >> phiRel[0] >> phiRel[1] >> phiRel[2] >> freq))
        return false;
    for (int k = 0; k < 3; ++k)
    {
        out.u[k] = u[k];
        out.i[k] = i[k];
        out.uPhi[k] = uPhi[k];
        out.phi[k] = uPhi[k] + phiRel[k];
    }
    out.freq = freq;
    return true;
}

/// A filesystem-safe stand-in for a port path -- "/dev/ttyUSB4" becomes
/// "_dev_ttyUSB4", good enough as a lock-file name, not meant to be unique
/// beyond that.
QString sanitizedForFilename(const QString &port)
{
    QString out = port;
    for (QChar &c : out)
    {
        if (!c.isLetterOrNumber())
            c = QLatin1Char('_');
    }
    return out;
}

/// Exclusive, non-blocking flock() on a lock file keyed by the port path, so
/// a second retomhold on the SAME port fails loudly and immediately instead
/// of silently contending with the first one. The returned fd must be kept
/// open (not closed) for the lock's lifetime -- flock() releases
/// automatically when the fd closes, including on process exit or crash, so
/// there is nothing to clean up explicitly.
int acquirePortLock(const QString &port)
{
    const QString lockPath = QStringLiteral("/tmp/retomhold-%1.lock").arg(sanitizedForFilename(port));
    const int fd = ::open(lockPath.toLocal8Bit().constData(), O_CREAT | O_RDWR, 0666);
    if (fd < 0)
    {
        std::fprintf(stderr, "ERROR: could not open lock file %s\n", lockPath.toLocal8Bit().constData());
        return -1;
    }
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0)
    {
        char heldBy[64] = {};
        const ssize_t n = ::read(fd, heldBy, sizeof(heldBy) - 1);
        std::fprintf(stderr,
            "ERROR: port %s is already held by another retomhold (lock file %s%s%s) -- not opening it, to "
            "avoid silently contending with whatever already has it. Find it with `pgrep -af retomhold` and "
            "kill it (plain `kill`, not -9) if it's stale.\n",
            port.toLocal8Bit().constData(), lockPath.toLocal8Bit().constData(), n > 0 ? ", pid=" : "",
            n > 0 ? heldBy : "");
        ::close(fd);
        return -1;
    }
    // Record our own PID so a stuck lock is easy to diagnose by hand.
    if (::ftruncate(fd, 0) == 0)
    {
        const QByteArray pidText = QByteArray::number(static_cast<qint64>(::getpid()));
        if (::write(fd, pidText.constData(), pidText.size()) < 0)
        { /* best-effort diagnostic only */
        }
    }
    return fd;
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QString port = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("/dev/ttyUSB0");
    const bool checkMode = argc > 2 && QString::fromLocal8Bit(argv[2]) == QLatin1String("check");
    const bool outContactMode = argc > 2 && QString::fromLocal8Bit(argv[2]) == QLatin1String("outcontact");
    const bool inContactsMode = argc > 2 && QString::fromLocal8Bit(argv[2]) == QLatin1String("incontacts");
    const bool specialMode = checkMode || outContactMode || inContactsMode;
    const int seconds = (argc > 2 && !specialMode) ? std::atoi(argv[2]) : 20;

    const int lockFd = acquirePortLock(port);
    if (lockFd < 0)
        return 1;

    std::signal(SIGTERM, handleStopSignal);
    std::signal(SIGINT, handleStopSignal);

    retom::RetomConfig cfg;
    retom::RetomDriver driver(cfg, std::make_unique<retom::FtdiTransport>(retom::kRetomVid, retom::kRetomPid, port));

    if (checkMode)
    {
        try
        {
            driver.connect(true);
            std::printf("checking RETOM voltage output on %s (applying a real single-phase test signal, "
                        "settling, then verifying)...\n",
                port.toLocal8Bit().constData());
            std::fflush(stdout);
            driver.verifyVoltageOutput();
            driver.disconnect();
            std::printf("PASS: RETOM voltage output confirmed\n");
            ::close(lockFd);
            return 0;
        }
        catch (const std::exception &e)
        {
            std::fprintf(stderr, "FAIL: %s\n", e.what());
            try
            {
                driver.safetyStop();
            }
            catch (...)
            {
            }
            try
            {
                driver.disconnect();
            }
            catch (...)
            {
            }
            ::close(lockFd);
            return 1;
        }
    }

    if (outContactMode)
    {
        if (argc < 6)
        {
            std::fprintf(stderr, "usage: retomhold <port> outcontact <number> <0|1> <seconds>\n");
            ::close(lockFd);
            return 2;
        }
        const int number = std::atoi(argv[3]);
        const bool closed = std::atoi(argv[4]) != 0;
        const int holdSeconds = std::atoi(argv[5]);
        try
        {
            driver.connect(true);
            std::printf("SET outcontact #%d -> %s, holding %ds\n", number, closed ? "closed" : "open", holdSeconds);
            std::fflush(stdout);
            driver.setOutContact(number, closed);
            for (int waited = 0; waited < holdSeconds && !g_stopRequested; ++waited)
                QThread::sleep(1);
            if (g_stopRequested)
            {
                std::printf("INTERRUPTED stopping early\n");
                std::fflush(stdout);
            }
            driver.setOutContact(number, false);
            driver.disconnect();
            std::printf("DONE outcontact #%d reset open, disconnected\n", number);
            ::close(lockFd);
            return 0;
        }
        catch (const std::exception &e)
        {
            std::fprintf(stderr, "ERROR: %s\n", e.what());
            try
            {
                driver.setOutContact(number, false);
            }
            catch (...)
            {
            }
            try
            {
                driver.disconnect();
            }
            catch (...)
            {
            }
            ::close(lockFd);
            return 1;
        }
    }

    if (inContactsMode)
    {
        try
        {
            driver.connect(true);
            const quint32 bits = driver.readInputContacts();
            std::printf("INCONTACTS raw=0x%08x", bits);
            for (int b = 0; b < 8; ++b)
                std::printf(" #%d=%d", b, (bits >> b) & 1);
            std::printf("\n");
            driver.disconnect();
            ::close(lockFd);
            return 0;
        }
        catch (const std::exception &e)
        {
            std::fprintf(stderr, "ERROR: %s\n", e.what());
            try
            {
                driver.disconnect();
            }
            catch (...)
            {
            }
            ::close(lockFd);
            return 1;
        }
    }

    try
    {
        driver.connect(true);
        std::printf("READY connected=%d enabled=%d\n", int(driver.isConnected()), int(driver.isEnabled()));
        std::fflush(stdout);
        // RETOMHOLD_OUTCONTACT=<number>:<0|1> -- set a discrete OUTPUT contact alongside
        // whatever analog signal this same hold is applying, for the SAME held duration. An
        // env var, not another positional arg, so it doesn't disturb the existing argument
        // layout (already overloaded with wobble-mode). Needed because RETOM's own port lock
        // means a *separate* retomhold outcontact call would force this process's analog
        // signal off first -- some callers (Suite S5's DI24 cases) need an armed analog
        // condition and a discrete output held at the same time, from the one process that
        // actually owns the port.
        int outContactNum = -1;
        if (const char *spec = std::getenv("RETOMHOLD_OUTCONTACT"))
        {
            const QString s = QString::fromLocal8Bit(spec);
            const int colon = s.indexOf(':');
            if (colon > 0)
            {
                outContactNum = s.left(colon).toInt();
                const bool closed = s.mid(colon + 1).toInt() != 0;
                std::printf("OUTCONTACT #%d -> %s\n", outContactNum, closed ? "closed" : "open");
                std::fflush(stdout);
                driver.setOutContact(outContactNum, closed);
            }
        }
        const bool readIncontactsFlag = std::getenv("RETOMHOLD_READ_INCONTACTS") != nullptr;
        const bool stdinControlFlag = std::getenv("RETOMHOLD_STDIN_CONTROL") != nullptr;
        if (stdinControlFlag)
        {
            // Detached immediately, not kept joinable: it blocks on
            // std::getline() until stdin closes, so joining could hang,
            // and a joinable std::thread whose destructor runs during
            // exception unwinding (e.g. driver.apply() throwing later in
            // this same try block) would call std::terminate() instead
            // of reaching the catch block below. Detaching up front makes
            // this thread's lifetime independent of the rest of main().
            std::thread(stdinReaderThread).detach();
        }
        // uPhi stays fixed for the whole hold, including any later
        // RETOMHOLD_STDIN_CONTROL re-applies -- declared here, outside the
        // argc>=13 block, so the sleep loop below can still see it.
        double uPhi[3] = { 0.0, -120.0, -240.0 };
        bool wobbled = false;
        if (argc >= 13)
        {
            retom::RetomSignalSet s;
            // Default to a proper symmetric three-phase voltage, not
            // RetomSignalSet's own {0,0,0} -- the common case, and the only
            // way the per-phase-relative phi[] below means what it says
            // unless the caller overrides uPhi explicitly.
            if (argc >= 16)
                for (int k = 0; k < 3; ++k)
                    uPhi[k] = std::atof(argv[13 + k]);
            s.uPhi = { uPhi[0], uPhi[1], uPhi[2] };
            for (int k = 0; k < 3; ++k)
            {
                s.u[k] = std::atof(argv[3 + k]);
                s.i[k] = std::atof(argv[6 + k]);
                // phi[k] as given is relative to this phase's own uPhi[k],
                // not an absolute phasor angle -- see the header comment.
                s.phi[k] = s.uPhi[k] + std::atof(argv[9 + k]);
            }
            s.freq = std::atof(argv[12]);
            std::printf("APPLY U=%.4g/%.4g/%.4g uPhi=%.4g/%.4g/%.4g I=%.4g/%.4g/%.4g phi=%.4g/%.4g/%.4g f=%.4g\n",
                s.u[0], s.u[1], s.u[2], s.uPhi[0], s.uPhi[1], s.uPhi[2], s.i[0], s.i[1], s.i[2], s.phi[0], s.phi[1],
                s.phi[2], s.freq);
            std::fflush(stdout);
            driver.apply(s);

            if (argc >= 19)
            {
                // Wobble: the held values are the centre. delta = 90 - phi_rel, tg_d = tan(delta).
                const double dCpct = std::atof(argv[16]);
                const double dTgdPct = std::atof(argv[17]);
                const double period = std::atof(argv[18]);
                constexpr double kPi = 3.14159265358979323846;
                constexpr int kWobbleStepSec = 3;
                wobbled = true;
                const retom::RetomSignalSet centre = s;
                std::printf("WOBBLE C +-%.4g%%, tgd +-%.4g%%-pt, period %.4g s\n", dCpct, dTgdPct, period);
                std::fflush(stdout);
                const auto t0 = std::chrono::steady_clock::now();
                for (int waited = 0; waited < seconds && !g_stopRequested; waited += kWobbleStepSec)
                {
                    for (int k = 0; k < kWobbleStepSec && !g_stopRequested; ++k)
                        QThread::sleep(1);
                    if (g_stopRequested)
                        break;
                    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                    retom::RetomSignalSet w = centre;
                    for (int k = 0; k < 3; ++k)
                    {
                        const double ang = 2 * kPi * t / period + k * 2 * kPi / 3;
                        const double deltaRel = 90.0 - (centre.phi[k] - centre.uPhi[k]);
                        const double tgd = std::tan(deltaRel * kPi / 180.0) + dTgdPct / 100.0 * std::sin(ang);
                        w.i[k] = centre.i[k] * (1.0 + dCpct / 100.0 * std::sin(ang + kPi / 2));
                        w.phi[k] = centre.uPhi[k] + 90.0 - std::atan(tgd) * 180.0 / kPi;
                    }
                    driver.apply(w);
                    std::printf("t=%.0f I=%.4f/%.4f/%.4f phiRel=%.4f/%.4f/%.4f\n", t, w.i[0], w.i[1], w.i[2],
                        w.phi[0] - w.uPhi[0], w.phi[1] - w.uPhi[1], w.phi[2] - w.uPhi[2]);
                    std::fflush(stdout);
                }
            }
        }
        else
        {
            std::printf("ZERO no signal applied\n");
            std::fflush(stdout);
        }
        // Sleep in short slices rather than one QThread::sleep(seconds), so
        // a SIGTERM/SIGINT can break out promptly and still reach the
        // graceful off()/disconnect() below instead of needing -9.
        for (int waited = 0; !wobbled && waited < seconds && !g_stopRequested; ++waited)
        {
            QThread::sleep(1);
            if (stdinControlFlag)
            {
                std::queue<std::string> pending;
                {
                    std::lock_guard<std::mutex> lock(g_stdinMutex);
                    std::swap(pending, g_stdinLines);
                }
                while (!pending.empty())
                {
                    retom::RetomSignalSet s;
                    if (parseApplyLine(pending.front(), uPhi, s))
                    {
                        driver.apply(s);
                        std::printf("APPLIED U=%.4g/%.4g/%.4g I=%.4g/%.4g/%.4g phi=%.4g/%.4g/%.4g f=%.4g\n", s.u[0],
                            s.u[1], s.u[2], s.i[0], s.i[1], s.i[2], s.phi[0], s.phi[1], s.phi[2], s.freq);
                        std::fflush(stdout);
                    }
                    else
                    {
                        std::fprintf(stderr, "WARN: ignoring malformed stdin line: %s\n", pending.front().c_str());
                        std::fflush(stderr);
                    }
                    pending.pop();
                }
            }
            if (readIncontactsFlag && waited % 2 == 0)
            {
                const quint32 bits = driver.readInputContacts();
                std::printf("INCONTACTS raw=0x%08x", bits);
                for (int b = 0; b < 8; ++b)
                    std::printf(" #%d=%d", b, (bits >> b) & 1);
                std::printf("\n");
                std::fflush(stdout);
            }
        }
        if (g_stopRequested)
        {
            std::printf("INTERRUPTED stopping early, still shutting down cleanly\n");
            std::fflush(stdout);
        }
        if (outContactNum >= 0)
            driver.setOutContact(outContactNum, false);
        driver.off();
        driver.disconnect();
        std::printf("DONE output off, disconnected\n");
        ::close(lockFd);
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "ERROR: %s\n", e.what());
        try
        {
            driver.safetyStop();
        }
        catch (...)
        {
        }
        try
        {
            driver.disconnect();
        }
        catch (...)
        {
        }
        ::close(lockFd);
        return 1;
    }
}
