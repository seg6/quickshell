#include "shortcut.hpp"
#include <optional>
#include <utility>

#include <Carbon/Carbon.h>
#include <qhash.h>
#include <qlist.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <qobject.h>
#include <qqmlinfo.h>
#include <qstring.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/logcat.hpp"

namespace qs::macos::shortcuts {

namespace {
QS_LOGGING_CATEGORY(logShortcut, "quickshell.macos.shortcuts", QtWarningMsg);

// 'qshk'
constexpr OSType SIGNATURE = 0x7173686b;

// One registration per key combination, shared by every GlobalShortcut that asks
// for it. During a reload the new configuration's shortcuts exist before the old
// ones are destroyed, and macOS refuses to register the same combination twice.
struct Registration {
	EventHotKeyRef ref = nullptr;
	quint32 id = 0;
	QList<GlobalShortcut*> users;
};

QHash<quint64, Registration> registrations; // NOLINT
quint32 nextId = 1;                         // NOLINT

quint64 comboKey(quint32 key, quint32 modifiers) {
	return (static_cast<quint64>(modifiers) << 32) | key;
}

const QHash<QString, quint32>& keyCodes() {
	static const auto codes = QHash<QString, quint32> {
	    {"a", kVK_ANSI_A},
	    {"b", kVK_ANSI_B},
	    {"c", kVK_ANSI_C},
	    {"d", kVK_ANSI_D},
	    {"e", kVK_ANSI_E},
	    {"f", kVK_ANSI_F},
	    {"g", kVK_ANSI_G},
	    {"h", kVK_ANSI_H},
	    {"i", kVK_ANSI_I},
	    {"j", kVK_ANSI_J},
	    {"k", kVK_ANSI_K},
	    {"l", kVK_ANSI_L},
	    {"m", kVK_ANSI_M},
	    {"n", kVK_ANSI_N},
	    {"o", kVK_ANSI_O},
	    {"p", kVK_ANSI_P},
	    {"q", kVK_ANSI_Q},
	    {"r", kVK_ANSI_R},
	    {"s", kVK_ANSI_S},
	    {"t", kVK_ANSI_T},
	    {"u", kVK_ANSI_U},
	    {"v", kVK_ANSI_V},
	    {"w", kVK_ANSI_W},
	    {"x", kVK_ANSI_X},
	    {"y", kVK_ANSI_Y},
	    {"z", kVK_ANSI_Z},
	    {"0", kVK_ANSI_0},
	    {"1", kVK_ANSI_1},
	    {"2", kVK_ANSI_2},
	    {"3", kVK_ANSI_3},
	    {"4", kVK_ANSI_4},
	    {"5", kVK_ANSI_5},
	    {"6", kVK_ANSI_6},
	    {"7", kVK_ANSI_7},
	    {"8", kVK_ANSI_8},
	    {"9", kVK_ANSI_9},
	    {"f1", kVK_F1},
	    {"f2", kVK_F2},
	    {"f3", kVK_F3},
	    {"f4", kVK_F4},
	    {"f5", kVK_F5},
	    {"f6", kVK_F6},
	    {"f7", kVK_F7},
	    {"f8", kVK_F8},
	    {"f9", kVK_F9},
	    {"f10", kVK_F10},
	    {"f11", kVK_F11},
	    {"f12", kVK_F12},
	    {"f13", kVK_F13},
	    {"f14", kVK_F14},
	    {"f15", kVK_F15},
	    {"f16", kVK_F16},
	    {"f17", kVK_F17},
	    {"f18", kVK_F18},
	    {"f19", kVK_F19},
	    {"f20", kVK_F20},
	    {"space", kVK_Space},
	    {"return", kVK_Return},
	    {"enter", kVK_Return},
	    {"tab", kVK_Tab},
	    {"escape", kVK_Escape},
	    {"esc", kVK_Escape},
	    {"delete", kVK_Delete},
	    {"backspace", kVK_Delete},
	    {"forwarddelete", kVK_ForwardDelete},
	    {"left", kVK_LeftArrow},
	    {"right", kVK_RightArrow},
	    {"up", kVK_UpArrow},
	    {"down", kVK_DownArrow},
	    {"home", kVK_Home},
	    {"end", kVK_End},
	    {"pageup", kVK_PageUp},
	    {"pagedown", kVK_PageDown},
	    {"`", kVK_ANSI_Grave},
	    {"grave", kVK_ANSI_Grave},
	    {"-", kVK_ANSI_Minus},
	    {"=", kVK_ANSI_Equal},
	    {"[", kVK_ANSI_LeftBracket},
	    {"]", kVK_ANSI_RightBracket},
	    {"\\", kVK_ANSI_Backslash},
	    {";", kVK_ANSI_Semicolon},
	    {"'", kVK_ANSI_Quote},
	    {",", kVK_ANSI_Comma},
	    {".", kVK_ANSI_Period},
	    {"/", kVK_ANSI_Slash},
	};

	return codes;
}

// Key code and Carbon modifier mask.
std::optional<std::pair<quint32, quint32>> parseShortcut(const QString& shortcut) {
	quint32 modifiers = 0;
	std::optional<quint32> key;

	for (const auto& rawPart: shortcut.split('+', Qt::SkipEmptyParts)) {
		auto part = rawPart.trimmed().toLower();

		if (part == "cmd" || part == "command" || part == "super" || part == "meta") {
			modifiers |= cmdKey;
		} else if (part == "ctrl" || part == "control") {
			modifiers |= controlKey;
		} else if (part == "alt" || part == "opt" || part == "option") {
			modifiers |= optionKey;
		} else if (part == "shift") {
			modifiers |= shiftKey;
		} else if (part == "fn") {
			modifiers |= kEventKeyModifierFnMask;
		} else {
			auto code = keyCodes().constFind(part);
			if (code == keyCodes().constEnd() || key.has_value()) return std::nullopt;
			key = *code;
		}
	}

	if (!key.has_value()) return std::nullopt;
	return std::make_pair(*key, modifiers);
}

OSStatus onHotKey(EventHandlerCallRef /*next*/, EventRef event, void* /*data*/) {
	EventHotKeyID hotKeyId;
	auto status = GetEventParameter(
	    event,
	    kEventParamDirectObject,
	    typeEventHotKeyID,
	    nullptr,
	    sizeof(hotKeyId),
	    nullptr,
	    &hotKeyId
	);

	if (status != noErr || hotKeyId.signature != SIGNATURE) return eventNotHandledErr;

	auto pressed = GetEventKind(event) == kEventHotKeyPressed;

	for (const auto& registration: registrations) {
		if (registration.id != hotKeyId.id) continue;
		// Copied, as a handler may destroy or change shortcuts.
		for (auto* shortcut: QList<GlobalShortcut*>(registration.users)) shortcut->handle(pressed);
	}

	return noErr;
}

void installHandler() {
	static auto installed = false;
	if (installed) return;
	installed = true;

	const EventTypeSpec events[] = {
	    {kEventClassKeyboard, kEventHotKeyPressed},
	    {kEventClassKeyboard, kEventHotKeyReleased},
	};

	InstallEventHandler(GetEventDispatcherTarget(), &onHotKey, 2, events, nullptr, nullptr);
}

} // namespace

GlobalShortcut::~GlobalShortcut() { this->unregister(); }

void GlobalShortcut::componentComplete() {
	this->complete = true;
	this->update();
}

void GlobalShortcut::setShortcut(const QString& shortcut) {
	if (shortcut == this->mShortcut) return;
	this->mShortcut = shortcut;
	emit this->shortcutChanged();
	this->update();
}

void GlobalShortcut::setEnabled(bool enabled) {
	if (enabled == this->mEnabled) return;
	this->mEnabled = enabled;
	emit this->enabledChanged();
	this->update();
}

void GlobalShortcut::setName(const QString& name) {
	if (name == this->mName) return;
	this->mName = name;
	emit this->nameChanged();
}

void GlobalShortcut::setDescription(const QString& description) {
	if (description == this->mDescription) return;
	this->mDescription = description;
	emit this->descriptionChanged();
}

void GlobalShortcut::handle(bool pressed) {
	if (pressed == this->mPressed) return;
	this->mPressed = pressed;
	emit this->pressedChanged();

	if (pressed) emit this->pressed();
	else emit this->released();
}

void GlobalShortcut::unregister() {
	if (this->hotKey == nullptr) return;
	this->hotKey = nullptr;

	auto it = registrations.find(this->combo);
	if (it != registrations.end()) {
		it->users.removeOne(this);

		if (it->users.isEmpty()) {
			UnregisterEventHotKey(it->ref);
			registrations.erase(it);
		}
	}

	if (this->mPressed) {
		this->mPressed = false;
		emit this->pressedChanged();
	}
}

void GlobalShortcut::update() {
	if (!this->complete) return;

	auto wasRegistered = this->registered();
	this->unregister();

	if (this->mEnabled && !this->mShortcut.isEmpty()) {
		auto parsed = parseShortcut(this->mShortcut);

		if (!parsed.has_value()) {
			qmlWarning(this) << "Could not understand shortcut \"" << this->mShortcut << "\".";
		} else {
			installHandler();

			this->combo = comboKey(parsed->first, parsed->second);
			auto it = registrations.find(this->combo);

			if (it == registrations.end()) {
				auto registration = Registration();
				registration.id = nextId++;

				auto status = RegisterEventHotKey(
				    parsed->first,
				    parsed->second,
				    EventHotKeyID {.signature = SIGNATURE, .id = registration.id},
				    GetEventDispatcherTarget(),
				    0,
				    &registration.ref
				);

				if (status == noErr && registration.ref != nullptr) {
					it = registrations.insert(this->combo, registration);
					qCDebug(logShortcut) << "Registered shortcut" << this->mShortcut;
				} else {
					qmlWarning(this) << "Could not register shortcut \"" << this->mShortcut
					                 << "\", it may be in use by another application.";
				}
			}

			if (it != registrations.end()) {
				it->users.append(this);
				this->hotKey = it->ref;
			}
		}
	}

	if (wasRegistered != this->registered()) emit this->registeredChanged();
}

} // namespace qs::macos::shortcuts
