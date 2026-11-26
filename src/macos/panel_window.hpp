#pragma once

#include <qnamespace.h>
#include <qobject.h>
#include <qpointer.h>
#include <qproperty.h>
#include <qqmlintegration.h>
#include <qquickwindow.h>
#include <qscreen.h>
#include <qtclasshelpermacros.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../core/doc.hpp"
#include "../core/util.hpp"
#include "../window/panelinterface.hpp"
#include "../window/proxywindow.hpp"

class MacPanelStack;

///! Stacking level of a panel on macOS.
/// See @@MacPanel.level.
namespace MacPanelLevel { // NOLINT
Q_NAMESPACE;
QML_ELEMENT;

enum Enum : quint8 {
	/// Part of the desktop, just above the desktop icons.
	Desktop = 0,
	/// Above the desktop, below normal windows.
	BelowWindows = 1,
	/// Above normal windows, below the Dock and the menu bar.
	AboveWindows = 2,
	/// Above everything, including the menu bar and fullscreen windows.
	Overlay = 3,
	/// The level macOS reserves for covering the whole screen. See @@MacSessionLock.
	Shield = 4,
};
Q_ENUM_NS(Enum);

} // namespace MacPanelLevel

///! Keyboard focus mode of a panel on macOS.
/// See @@MacPanel.keyboardFocus.
namespace MacKeyboardFocus { // NOLINT
Q_NAMESPACE;
QML_ELEMENT;

enum Enum : quint8 {
	/// No keyboard input will be accepted.
	None = 0,
	/// The panel takes keyboard focus for as long as it is visible.
	/// Focus returns to the previously active application afterwards.
	Exclusive = 1,
	/// The panel can be given keyboard focus by clicking it.
	OnDemand = 2,
};
Q_ENUM_NS(Enum);

} // namespace MacKeyboardFocus

class MacPanelEventFilter: public QObject {
	Q_OBJECT;

public:
	explicit MacPanelEventFilter(QObject* parent = nullptr): QObject(parent) {}

signals:
	void surfaceCreated();

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
};

///! macOS specific panel window properties.
/// Decorationless window pinned to the screen, backed by a borderless Cocoa window.
///
/// #### Attached object
/// `MacPanel` works as an attached object of @@Quickshell.PanelWindow which you can use
/// to set macOS specific properties, the same way `WlrLayershell` does on Wayland.
///
/// ```qml
/// PanelWindow {
///   // When PanelWindow is backed by Cocoa this will work
///   MacPanel.level: MacPanelLevel.Desktop
/// }
/// ```
///
/// macOS has no way for a window to reserve space at a screen edge, so
/// @@Quickshell.PanelWindow.exclusiveZone only affects the placement of other panels.
class MacPanelWindow: public ProxyWindowBase {
	QSDOC_BASECLASS(PanelWindowInterface);
	// clang-format off
	Q_OBJECT;
	/// The stacking level of the panel. Defaults to `MacPanelLevel.AboveWindows`.
	Q_PROPERTY(MacPanelLevel::Enum level READ level WRITE setLevel NOTIFY levelChanged);
	/// The degree of keyboard focus taken. Defaults to `MacKeyboardFocus.None`.
	Q_PROPERTY(MacKeyboardFocus::Enum keyboardFocus READ keyboardFocus WRITE setKeyboardFocus NOTIFY keyboardFocusChanged);
	/// If the panel is shown on every space rather than only the one it was opened on. Defaults to true.
	Q_PROPERTY(bool allSpaces READ allSpaces WRITE setAllSpaces NOTIFY allSpacesChanged);
	/// If the panel is also shown on top of fullscreen applications. Defaults to false,
	/// except for panels at `MacPanelLevel.Overlay` which are always shown.
	Q_PROPERTY(bool visibleInFullscreen READ visibleInFullscreen WRITE setVisibleInFullscreen NOTIFY visibleInFullscreenChanged);

	QSDOC_HIDE Q_PROPERTY(Anchors anchors READ anchors WRITE setAnchors NOTIFY anchorsChanged);
	QSDOC_HIDE Q_PROPERTY(qint32 exclusiveZone READ exclusiveZone WRITE setExclusiveZone NOTIFY exclusiveZoneChanged);
	QSDOC_HIDE Q_PROPERTY(ExclusionMode::Enum exclusionMode READ exclusionMode WRITE setExclusionMode NOTIFY exclusionModeChanged);
	QSDOC_HIDE Q_PROPERTY(Margins margins READ margins WRITE setMargins NOTIFY marginsChanged);
	QSDOC_HIDE Q_PROPERTY(bool aboveWindows READ aboveWindows WRITE setAboveWindows NOTIFY levelChanged);
	QSDOC_HIDE Q_PROPERTY(bool focusable READ focusable WRITE setFocusable NOTIFY keyboardFocusChanged);
	QML_NAMED_ELEMENT(MacPanel);
	QML_ATTACHED(MacPanelWindow);
	// clang-format on

public:
	explicit MacPanelWindow(QObject* parent = nullptr);
	~MacPanelWindow() override;
	Q_DISABLE_COPY_MOVE(MacPanelWindow);

	void connectWindow() override;
	void onPolished() override;

	void trySetWidth(qint32 implicitWidth) override;
	void trySetHeight(qint32 implicitHeight) override;

	void setScreen(QuickshellScreenInfo* screen) override;

	[[nodiscard]] MacPanelLevel::Enum level() const { return this->bLevel; }
	void setLevel(MacPanelLevel::Enum level) { this->bLevel = level; }

	[[nodiscard]] MacKeyboardFocus::Enum keyboardFocus() const { return this->bKeyboardFocus; }
	void setKeyboardFocus(MacKeyboardFocus::Enum focus) { this->bKeyboardFocus = focus; }

	[[nodiscard]] bool allSpaces() const { return this->bAllSpaces; }
	void setAllSpaces(bool allSpaces) { this->bAllSpaces = allSpaces; }

	[[nodiscard]] bool visibleInFullscreen() const { return this->bVisibleInFullscreen; }
	void setVisibleInFullscreen(bool visible) { this->bVisibleInFullscreen = visible; }

	[[nodiscard]] bool aboveWindows() const { return this->bLevel > MacPanelLevel::BelowWindows; }
	void setAboveWindows(bool aboveWindows) {
		this->bLevel = aboveWindows ? MacPanelLevel::AboveWindows : MacPanelLevel::BelowWindows;
	}

	[[nodiscard]] bool focusable() const { return this->bKeyboardFocus != MacKeyboardFocus::None; }
	void setFocusable(bool focusable) {
		this->bKeyboardFocus = focusable ? MacKeyboardFocus::OnDemand : MacKeyboardFocus::None;
	}

	[[nodiscard]] Anchors anchors() const { return this->bAnchors; }
	void setAnchors(Anchors anchors) { this->bAnchors = anchors; }

	[[nodiscard]] qint32 exclusiveZone() const { return this->bExclusiveZone; }
	void setExclusiveZone(qint32 exclusiveZone) {
		Qt::beginPropertyUpdateGroup();
		this->bExclusiveZone = exclusiveZone;
		this->bExclusionMode = ExclusionMode::Normal;
		Qt::endPropertyUpdateGroup();
	}

	[[nodiscard]] ExclusionMode::Enum exclusionMode() const { return this->bExclusionMode; }
	void setExclusionMode(ExclusionMode::Enum exclusionMode) { this->bExclusionMode = exclusionMode; }

	[[nodiscard]] Margins margins() const { return this->bMargins; }
	void setMargins(Margins margins) { this->bMargins = margins; }

	static MacPanelWindow* qmlAttachedProperties(QObject* object);

signals:
	void levelChanged();
	void keyboardFocusChanged();
	void allSpacesChanged();
	void visibleInFullscreenChanged();
	QSDOC_HIDE void anchorsChanged();
	QSDOC_HIDE void exclusiveZoneChanged();
	QSDOC_HIDE void exclusionModeChanged();
	QSDOC_HIDE void marginsChanged();

private slots:
	void nativeInit();
	void onVisibleChanged();
	void updateDimensionsSlot();

private:
	void updateScreen();
	void updateNative();
	void updateFocus();
	void updateZone();
	void updateDimensions(bool propagate = true);
	void updateDimensionsCb() { this->updateDimensions(); }

	QPointer<QScreen> mTrackedScreen = nullptr;
	EngineGeneration* knownGeneration = nullptr;
	MacPanelEventFilter eventFilter;
	bool holdsFocus = false;

	// clang-format off
	Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(MacPanelWindow, MacPanelLevel::Enum, bLevel, MacPanelLevel::AboveWindows, &MacPanelWindow::levelChanged);
	Q_OBJECT_BINDABLE_PROPERTY(MacPanelWindow, MacKeyboardFocus::Enum, bKeyboardFocus, &MacPanelWindow::keyboardFocusChanged);
	Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(MacPanelWindow, bool, bAllSpaces, true, &MacPanelWindow::allSpacesChanged);
	Q_OBJECT_BINDABLE_PROPERTY(MacPanelWindow, bool, bVisibleInFullscreen, &MacPanelWindow::visibleInFullscreenChanged);
	Q_OBJECT_BINDABLE_PROPERTY(MacPanelWindow, Anchors, bAnchors, &MacPanelWindow::anchorsChanged);
	Q_OBJECT_BINDABLE_PROPERTY(MacPanelWindow, Margins, bMargins, &MacPanelWindow::marginsChanged);
	Q_OBJECT_BINDABLE_PROPERTY(MacPanelWindow, qint32, bExclusiveZone, &MacPanelWindow::exclusiveZoneChanged);
	Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(MacPanelWindow, ExclusionMode::Enum, bExclusionMode, ExclusionMode::Auto, &MacPanelWindow::exclusionModeChanged);
	Q_OBJECT_BINDABLE_PROPERTY(MacPanelWindow, qint32, bcExclusiveZone);
	Q_OBJECT_BINDABLE_PROPERTY(MacPanelWindow, Qt::Edge, bcExclusionEdge);

	QS_BINDING_SUBSCRIBE_METHOD(MacPanelWindow, bLevel, updateNative, onValueChanged);
	QS_BINDING_SUBSCRIBE_METHOD(MacPanelWindow, bAllSpaces, updateNative, onValueChanged);
	QS_BINDING_SUBSCRIBE_METHOD(MacPanelWindow, bVisibleInFullscreen, updateNative, onValueChanged);
	QS_BINDING_SUBSCRIBE_METHOD(MacPanelWindow, bKeyboardFocus, updateFocus, onValueChanged);
	QS_BINDING_SUBSCRIBE_METHOD(MacPanelWindow, bAnchors, updateDimensionsCb, onValueChanged);
	QS_BINDING_SUBSCRIBE_METHOD(MacPanelWindow, bMargins, updateDimensionsCb, onValueChanged);
	QS_BINDING_SUBSCRIBE_METHOD(MacPanelWindow, bcExclusiveZone, updateZone, onValueChanged);
	// clang-format on

	friend class MacPanelStack;
};

class MacPanelInterface: public PanelWindowInterface {
	Q_OBJECT;

public:
	explicit MacPanelInterface(QObject* parent = nullptr);

	void onReload(QObject* oldInstance) override;

	[[nodiscard]] ProxyWindowBase* proxyWindow() const override;

	// NOLINTBEGIN
	[[nodiscard]] Anchors anchors() const override;
	void setAnchors(Anchors anchors) override;

	[[nodiscard]] Margins margins() const override;
	void setMargins(Margins margins) override;

	[[nodiscard]] qint32 exclusiveZone() const override;
	void setExclusiveZone(qint32 exclusiveZone) override;

	[[nodiscard]] ExclusionMode::Enum exclusionMode() const override;
	void setExclusionMode(ExclusionMode::Enum exclusionMode) override;

	[[nodiscard]] bool aboveWindows() const override;
	void setAboveWindows(bool aboveWindows) override;

	[[nodiscard]] bool focusable() const override;
	void setFocusable(bool focusable) override;
	// NOLINTEND

private:
	MacPanelWindow* panel;

	friend class MacPanelWindow;
};
