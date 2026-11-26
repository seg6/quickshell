#pragma once

#include <qobject.h>
#include <qqmlintegration.h>
#include <qqmlparserstatus.h>
#include <qstring.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace qs::macos::shortcuts {

///! System wide keyboard shortcut.
/// The counterpart of @@Quickshell.Hyprland.GlobalShortcut. On macOS the key
/// combination is registered by Quickshell itself, so it is part of the shortcut.
///
/// ```qml
/// GlobalShortcut {
///   shortcut: "cmd+shift+space"
///   onPressed: launcher.visible = !launcher.visible
/// }
/// ```
///
/// A shortcut is written as modifiers and one key joined by `+`. Modifiers are
/// `cmd`, `ctrl`, `alt` (or `opt`), `shift` and `fn`. Keys are letters, digits,
/// `f1` to `f20`, `space`, `return`, `tab`, `escape`, `delete`, the arrow keys
/// (`left`, `right`, `up`, `down`) and punctuation such as `` ` `` or `/`.
/// Keys are matched by their position on a US keyboard.
///
/// > [!NOTE] Combinations macOS uses itself, such as `cmd+space` for Spotlight,
/// > only arrive once the system shortcut is turned off in System Settings.
class GlobalShortcut
    : public QObject
    , public QQmlParserStatus {
	Q_OBJECT;
	Q_INTERFACES(QQmlParserStatus);
	// clang-format off
	/// The key combination. See the type description for the format.
	Q_PROPERTY(QString shortcut READ shortcut WRITE setShortcut NOTIFY shortcutChanged);
	/// If the shortcut is active. Defaults to true.
	Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged);
	/// If the keys are currently held down.
	Q_PROPERTY(bool pressed READ isPressed NOTIFY pressedChanged);
	/// If the combination was accepted by the system. False for combinations that
	/// could not be parsed or are already taken by another application.
	Q_PROPERTY(bool registered READ registered NOTIFY registeredChanged);
	/// A name for the shortcut. Not used by macOS, present for parity.
	Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged);
	/// A description of the shortcut. Not used by macOS, present for parity.
	Q_PROPERTY(QString description READ description WRITE setDescription NOTIFY descriptionChanged);
	// clang-format on
	QML_ELEMENT;

public:
	explicit GlobalShortcut(QObject* parent = nullptr): QObject(parent) {}
	~GlobalShortcut() override;
	Q_DISABLE_COPY_MOVE(GlobalShortcut);

	void classBegin() override {}
	void componentComplete() override;

	[[nodiscard]] QString shortcut() const { return this->mShortcut; }
	void setShortcut(const QString& shortcut);

	[[nodiscard]] bool enabled() const { return this->mEnabled; }
	void setEnabled(bool enabled);

	[[nodiscard]] bool isPressed() const { return this->mPressed; }
	[[nodiscard]] bool registered() const { return this->hotKey != nullptr; }

	[[nodiscard]] QString name() const { return this->mName; }
	void setName(const QString& name);

	[[nodiscard]] QString description() const { return this->mDescription; }
	void setDescription(const QString& description);

	// Called by the event handler.
	void handle(bool pressed);

signals:
	/// The keys were pressed.
	void pressed();
	/// The keys were released.
	void released();
	void shortcutChanged();
	void enabledChanged();
	void pressedChanged();
	void registeredChanged();
	void nameChanged();
	void descriptionChanged();

private:
	void update();
	void unregister();

	QString mShortcut;
	QString mName;
	QString mDescription;
	bool mEnabled = true;
	bool mPressed = false;
	bool complete = false;
	quint64 combo = 0;
	void* hotKey = nullptr;
};

} // namespace qs::macos::shortcuts
