import QtQuick
import Quickshell
import Quickshell.Services.Pam

// Starts a PAM conversation and answers with a wrong password, which must end
// in a failed result rather than a crash or an error.
ShellRoot {
	PamContext {
		id: pam
		config: "screensaver"
		onPamMessage: {
			console.log("pam message", JSON.stringify(message), "responseRequired", responseRequired, "visible", responseVisible);
			if (responseRequired) respond("definitely not the password");
		}
		onCompleted: result => console.log("pam completed", PamResult.toString(result))
		onError: error => console.log("pam error", PamError.toString(error))
		Component.onCompleted: console.log("pam started", start())
	}
}
