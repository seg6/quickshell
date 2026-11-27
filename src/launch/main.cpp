#include "main.hpp"
#include <algorithm>
#include <cerrno>

#include <fcntl.h>
#include <qcoreapplication.h>
#include <qdatastream.h>
#include <qdatetime.h>
#include <qdebug.h>
#include <qlogging.h>
#include <qtenvironmentvariables.h>
#include <unistd.h>
#ifdef __APPLE__
#include <array>

#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/syslimits.h>

// Not in the public headers. Present since macOS 10.8 and used by launchd for
// the ProcessType key of a job.
extern "C" int posix_spawnattr_setprocesstype_np(posix_spawnattr_t* attributes, int type)
    __attribute__((weak_import));
constexpr int PROC_TYPE_APP_DEFAULT = 0x00000100;
#endif

#include "../core/instanceinfo.hpp"
#include "../core/logging.hpp"
#include "../core/paths.hpp"
#include "build.hpp"
#include "launch_p.hpp"

#if CRASH_HANDLER
#include "../crash/main.hpp"
#endif

namespace qs::launch {

namespace {

void checkCrashRelaunch(char** argv) {
#if CRASH_HANDLER
	auto lastInfoFdStr = qEnvironmentVariable("__QUICKSHELL_CRASH_INFO_FD");
	auto dumpPid = qEnvironmentVariable("__QUICKSHELL_CRASH_DUMP_PID").toInt();

	if (!lastInfoFdStr.isEmpty()) {
		auto lastInfoFd = lastInfoFdStr.toInt();

		RelaunchInfo info;

		{
			QFile file;
			if (!file.open(lastInfoFd, QFile::ReadOnly, QFile::AutoCloseHandle)) {
				qFatal() << "Failed to open crash info fd. Cannot restart.";
			}

			file.seek(0);

			auto ds = QDataStream(&file);
			ds >> info;
		}

		qunsetenv("__QUICKSHELL_CRASH_INFO_FD");
		qunsetenv("__QUICKSHELL_CRASH_DUMP_PID");
		qunsetenv("__QUICKSHELL_CRASH_SIGNAL");

		LogManager::init(
		    !info.noColor,
		    info.timestamp,
		    info.sparseLogsOnly,
		    info.defaultLogLevel,
		    info.logRules
		);

		qCritical().nospace() << "Quickshell has crashed under pid " << dumpPid
		                      << " (Coredumps will be available under that pid.)";

		qCritical() << "Further crash information is stored under"
		            << QsPaths::crashDir(info.instance.instanceId).path();

		if (info.instance.launchTime.msecsTo(QDateTime::currentDateTime()) < 10000) {
			qCritical() << "Quickshell crashed within 10 seconds of launching. Not restarting to avoid "
			               "a crash loop.";
			exit(-1); // NOLINT
		} else {
			qCritical() << "Quickshell has been restarted.";

			launch({.configPath = info.instance.configPath}, argv);
		}
	}
#endif
}

#ifdef __APPLE__
// File watching can hold a descriptor per watched path and the default soft
// limit on macOS is 256, which larger configurations exceed.
void raiseFileLimit() {
	struct rlimit limit {};
	if (getrlimit(RLIMIT_NOFILE, &limit) != 0) return;

	auto wanted = std::min(limit.rlim_max, static_cast<rlim_t>(OPEN_MAX));
	if (limit.rlim_cur >= wanted) return;

	limit.rlim_cur = wanted;
	setrlimit(RLIMIT_NOFILE, &limit);
}

// macOS schedules a process by how it was started. Only one started as an
// application gets its wakeups on time: from a terminal, over ssh or from a
// launch agent without a process type, they are coalesced to save power and
// frames arrive up to 50 ms late. The type is fixed when a process is spawned,
// so the shell replaces itself with a copy that was spawned as an application.
//
// This does not make up for everything. What the shell was started by still
// counts: see the note on QSG_NO_VSYNC in launch.cpp, and BUILD.md for how to
// start it so that neither is needed.
void becomeApplication(char** argv) {
	constexpr auto* MARKER = "__QUICKSHELL_APP_TYPE";
	if (qEnvironmentVariableIsSet(MARKER)) return;
	if (posix_spawnattr_setprocesstype_np == nullptr) return;

	posix_spawnattr_t attributes;
	if (posix_spawnattr_init(&attributes) != 0) return;

	// Replace this process instead of starting another one, which keeps the
	// process id, the open files and whoever is waiting for the shell to exit.
	posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETEXEC);
	posix_spawnattr_setprocesstype_np(&attributes, PROC_TYPE_APP_DEFAULT);

	auto path = std::array<char, PATH_MAX> {};
	auto size = static_cast<uint32_t>(path.size());

	if (_NSGetExecutablePath(path.data(), &size) == 0) {
		qputenv(MARKER, "1");
		// Only returns if it failed, in which case the shell carries on as it is.
		posix_spawn(nullptr, path.data(), nullptr, &attributes, argv, *_NSGetEnviron());
	}

	posix_spawnattr_destroy(&attributes);
}
#endif

} // namespace

int DAEMON_PIPE = -1; // NOLINT

void exitDaemon(int code) {
	if (DAEMON_PIPE == -1) return;

	if (write(DAEMON_PIPE, &code, sizeof(int)) == -1) {
		qCritical().nospace() << "Failed to write daemon exit command with error code " << errno << ": "
		                      << qt_error_string();
	}

	close(DAEMON_PIPE);

	auto fd = open("/dev/null", O_RDWR);
	if (fd == -1) {
		qCritical().nospace() << "Failed to open /dev/null for daemon stdio" << errno << ": "
		                      << qt_error_string();
		return;
	}

	if (dup2(fd, STDIN_FILENO) != STDIN_FILENO) { // NOLINT
		qCritical().nospace() << "Failed to set daemon stdin to /dev/null" << errno << ": "
		                      << qt_error_string();
	}

	if (dup2(fd, STDOUT_FILENO) != STDOUT_FILENO) { // NOLINT
		qCritical().nospace() << "Failed to set daemon stdout to /dev/null" << errno << ": "
		                      << qt_error_string();
	}

	if (dup2(fd, STDERR_FILENO) != STDERR_FILENO) { // NOLINT
		qCritical().nospace() << "Failed to set daemon stderr to /dev/null" << errno << ": "
		                      << qt_error_string();
	}

	close(fd);
}

int main(int argc, char** argv) {
	QCoreApplication::setApplicationName("quickshell");

#if CRASH_HANDLER
	qsCheckCrash(argc, argv);
#endif

#ifdef __APPLE__
	becomeApplication(argv);
	raiseFileLimit();
#endif

	checkCrashRelaunch(argv);
	auto code = runCommand(argc, argv);

	exitDaemon(code);
	return code;
}

} // namespace qs::launch
