#include "subprocess.hpp"
#include <array>
#include <cstdio>
#include <ostream>
#include <string>
#include <vector>

#include <qlogging.h>
#include <qloggingcategory.h>
#include <qstring.h>
#include <sched.h>
#if defined(__FreeBSD__) || defined(__APPLE__)
#include <security/pam_types.h>
#else
#include <security/_pam_types.h>
#endif
#include <security/pam_appl.h>
#include <unistd.h>
#ifdef __APPLE__
#include <cstdlib>

#include <mach-o/dyld.h>
#include <spawn.h>

extern char** environ; // NOLINT
#endif

#include "conversation.hpp"
#include "ipc.hpp"

#ifdef __APPLE__
namespace {

constexpr const char* HELPER_FDS_ENV = "__QUICKSHELL_PAM_FDS";
constexpr const char* HELPER_CONFIG_ENV = "__QUICKSHELL_PAM_CONFIG";
constexpr const char* HELPER_USER_ENV = "__QUICKSHELL_PAM_USER";
constexpr const char* HELPER_LOG_ENV = "__QUICKSHELL_PAM_LOG";

// On macOS the conversation runs in a fresh copy of this executable, as PAM
// modules there use system frameworks that do not survive fork() without exec().
// This runs before main() and takes over the process when it is that copy.
[[gnu::constructor]] void runHelperIfRequested() {
	const auto* fds = getenv(HELPER_FDS_ENV); // NOLINT
	if (fds == nullptr) return;

	auto fdIn = -1;
	auto fdOut = -1;
	if (sscanf(fds, "%d,%d", &fdIn, &fdOut) != 2) _exit(1); // NOLINT

	const auto* config = getenv(HELPER_CONFIG_ENV); // NOLINT
	const auto* user = getenv(HELPER_USER_ENV);     // NOLINT
	auto log = getenv(HELPER_LOG_ENV) != nullptr;   // NOLINT
	if (config == nullptr || user == nullptr) _exit(1);

	{
		auto subprocess = PamSubprocess(log, fdIn, fdOut);
		auto code = subprocess.exec("", config, user);
		subprocess.sendCode(code);
	}

	_exit(0);
}

pid_t spawnHelper(PamIpcPipes* pipes, const QString& config, const QString& user, bool log) {
	auto toSubprocess = std::array<int, 2>();
	auto fromSubprocess = std::array<int, 2>();

	if (pipe(toSubprocess.data()) == -1 || pipe(fromSubprocess.data()) == -1) return 0;

	auto path = std::array<char, 4096>();
	auto pathSize = static_cast<uint32_t>(path.size());
	if (_NSGetExecutablePath(path.data(), &pathSize) != 0) return 0;

	// The helper's environment is this one plus its instructions.
	auto env = std::vector<std::string>();
	for (auto** entry = environ; *entry != nullptr; ++entry) env.emplace_back(*entry); // NOLINT
	env.push_back(
	    std::string(HELPER_FDS_ENV) + "=" + std::to_string(toSubprocess[0]) + ","
	    + std::to_string(fromSubprocess[1])
	);
	env.push_back(std::string(HELPER_CONFIG_ENV) + "=" + config.toStdString());
	env.push_back(std::string(HELPER_USER_ENV) + "=" + user.toStdString());
	if (log) env.push_back(std::string(HELPER_LOG_ENV) + "=1");

	auto envp = std::vector<char*>();
	for (auto& entry: env) envp.push_back(entry.data());
	envp.push_back(nullptr);

	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_addclose(&actions, toSubprocess[1]);
	posix_spawn_file_actions_addclose(&actions, fromSubprocess[0]);

	char* argv[] = {path.data(), nullptr}; // NOLINT
	pid_t pid = 0;
	auto result = posix_spawn(&pid, path.data(), &actions, nullptr, argv, envp.data()); // NOLINT
	posix_spawn_file_actions_destroy(&actions);

	close(toSubprocess[0]);
	close(fromSubprocess[1]);

	if (result != 0) {
		close(toSubprocess[1]);
		close(fromSubprocess[0]);
		return -1;
	}

	pipes->fdIn = fromSubprocess[0];
	pipes->fdOut = toSubprocess[1];
	return pid;
}

} // namespace
#endif

pid_t PamConversation::createSubprocess(
    PamIpcPipes* pipes,
    const QString& configDir,
    const QString& config,
    const QString& user
) {
#ifdef __APPLE__
	(void) configDir;
	return spawnHelper(pipes, config, user, logPam().isDebugEnabled());
#else
	auto toSubprocess = std::array<int, 2>();
	auto fromSubprocess = std::array<int, 2>();

	if (pipe(toSubprocess.data()) == -1 || pipe(fromSubprocess.data()) == -1) {
		qCDebug(logPam) << "Failed to create pipes for subprocess.";
		return 0;
	}

	auto* configDirF = strdup(configDir.toStdString().c_str()); // NOLINT (include)
	auto* configF = strdup(config.toStdString().c_str());       // NOLINT (include)
	auto* userF = strdup(user.toStdString().c_str());           // NOLINT (include)
	auto log = logPam().isDebugEnabled();

	auto pid = fork();

	if (pid < 0) {
		qCDebug(logPam) << "Failed to fork for subprocess.";
	} else if (pid == 0) {
		close(toSubprocess[1]);   // close w
		close(fromSubprocess[0]); // close r

		{
			auto subprocess = PamSubprocess(log, toSubprocess[0], fromSubprocess[1]);
			auto code = subprocess.exec(configDirF, configF, userF);
			subprocess.sendCode(code);
		}

		free(configDirF); // NOLINT
		free(configF);    // NOLINT
		free(userF);      // NOLINT

		// do not do cleanup that may affect the parent
		_exit(0);
	} else {
		close(toSubprocess[0]);   // close r
		close(fromSubprocess[1]); // close w

		pipes->fdIn = fromSubprocess[0];
		pipes->fdOut = toSubprocess[1];

		free(configDirF); // NOLINT
		free(configF);    // NOLINT
		free(userF);      // NOLINT

		return pid;
	}

	return -1; // should never happen but lint
#endif
}

PamIpcExitCode PamSubprocess::exec(const char* configDir, const char* config, const char* user) {
	logIf(this->log) << "Waiting for parent confirmation..." << std::endl;

	auto conv = pam_conv {
	    .conv = &PamSubprocess::conversation,
	    .appdata_ptr = this,
	};

	pam_handle_t* handle = nullptr;

	logIf(this->log) << "Starting pam session for user \"" << user << "\" with config \"" << config
	                 << "\" in dir \"" << configDir << "\"" << std::endl;

#if defined(__FreeBSD__) || defined(__APPLE__)
	// OpenPAM cannot be pointed at another configuration directory.
	auto result = pam_start(config, user, &conv, &handle);
#else
	auto result = pam_start_confdir(config, user, &conv, configDir, &handle);
#endif

	if (result != PAM_SUCCESS) {
		logIf(true) << "Unable to start pam conversation with error \"" << pam_strerror(handle, result)
		            << "\" (code " << result << ")" << std::endl;
		return PamIpcExitCode::StartFailed;
	}

	result = pam_authenticate(handle, 0);
	PamIpcExitCode code = PamIpcExitCode::OtherError;

	switch (result) {
	case PAM_SUCCESS:
		logIf(this->log) << "Authenticated successfully." << std::endl;
		code = PamIpcExitCode::Success;
		break;
	case PAM_AUTH_ERR:
		logIf(this->log) << "Failed to authenticate." << std::endl;
		code = PamIpcExitCode::AuthFailed;
		break;
	case PAM_MAXTRIES:
		logIf(this->log) << "Failed to authenticate due to hitting max tries." << std::endl;
		code = PamIpcExitCode::MaxTries;
		break;
	default:
		logIf(true) << "Error while authenticating: \"" << pam_strerror(handle, result) << "\" (code "
		            << result << ")" << std::endl;
		code = PamIpcExitCode::PamError;
		break;
	}

	result = pam_end(handle, result);
	if (result != PAM_SUCCESS) {
		logIf(true) << "Error in pam_end: \"" << pam_strerror(handle, result) << "\" (code " << result
		            << ")" << std::endl;
	}

	return code;
}

void PamSubprocess::sendCode(PamIpcExitCode code) {
	{
		auto eventType = PamIpcEvent::Exit;
		auto ok = this->pipes.writeBytes(reinterpret_cast<char*>(&eventType), sizeof(PamIpcEvent));

		if (!ok) goto fail;

		ok = this->pipes.writeBytes(reinterpret_cast<char*>(&code), sizeof(PamIpcExitCode));

		if (!ok) goto fail;

		return;
	}

fail:
	_exit(1);
}

int PamSubprocess::conversation(
    int msgCount,
    const pam_message** msgArray,
    pam_response** responseArray,
    void* appdata
) {
	auto* delegate = static_cast<PamSubprocess*>(appdata);

	// freed by libc so must be alloc'd by it.
	auto* responses = static_cast<pam_response*>(calloc(msgCount, sizeof(pam_response))); // NOLINT

	for (auto i = 0; i < msgCount; i++) {
		const auto* message = msgArray[i]; // NOLINT
		auto& response = responses[i];     // NOLINT

		auto msgString = std::string(message->msg);
		auto req = PamIpcRequestFlags {
		    .echo = message->msg_style != PAM_PROMPT_ECHO_OFF,
		    .error = message->msg_style == PAM_ERROR_MSG,
		    .responseRequired =
		        message->msg_style == PAM_PROMPT_ECHO_OFF || message->msg_style == PAM_PROMPT_ECHO_ON,
		};

		logIf(delegate->log) << "Relaying pam message: \"" << msgString << "\" echo: " << req.echo
		                     << " error: " << req.error << " responseRequired: " << req.responseRequired
		                     << std::endl;

		auto eventType = PamIpcEvent::Request;
		auto ok = delegate->pipes.writeBytes(reinterpret_cast<char*>(&eventType), sizeof(PamIpcEvent));

		if (!ok) goto fail;

		ok =
		    delegate->pipes.writeBytes(reinterpret_cast<const char*>(&req), sizeof(PamIpcRequestFlags));

		if (!ok) goto fail;
		if (!delegate->pipes.writeString(msgString)) goto fail;

		if (req.responseRequired) {
			auto ok = false;
			auto resp = delegate->pipes.readString(&ok);
			if (!ok) _exit(static_cast<int>(PamIpcExitCode::OtherError));
			logIf(delegate->log) << "Got response for request.";

			response.resp = strdup(resp.c_str()); // NOLINT (include)
		}
	}

	*responseArray = responses;
	return PAM_SUCCESS;

fail:
	free(responses); // NOLINT
	_exit(1);
}
