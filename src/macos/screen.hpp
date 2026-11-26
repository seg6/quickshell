#pragma once

#include <qobject.h>
#include <qpointer.h>
#include <qproperty.h>
#include <qqmlintegration.h>
#include <qrect.h>
#include <qscreen.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../core/qmlscreen.hpp"
#include "../core/types.hpp"

///! macOS specific information about a screen.
/// Reports the parts of a screen macOS uses for itself, which
/// @@Quickshell.ShellScreen does not know about.
///
/// ```qml
/// PanelWindow {
///   id: bar
///   MacScreen { id: info; screen: bar.screen }
///   implicitHeight: info.menuBarHeight
/// }
/// ```
///
/// All rectangles are relative to the top left of the screen.
class MacScreen: public QObject {
	// clang-format off
	Q_OBJECT;
	/// The screen to report on.
	Q_PROPERTY(QuickshellScreenInfo* screen READ screen WRITE setScreen NOTIFY screenChanged);
	/// Space at each edge covered by the camera housing or rounded corners.
	Q_PROPERTY(Margins safeArea READ safeArea NOTIFY infoChanged);
	/// If the screen has a camera housing (a notch) cut into its top edge.
	Q_PROPERTY(bool hasNotch READ hasNotch NOTIFY infoChanged);
	/// The area of the top edge left of the camera housing. Empty without one.
	Q_PROPERTY(QRect notchLeftArea READ notchLeftArea NOTIFY infoChanged);
	/// The area of the top edge right of the camera housing. Empty without one.
	Q_PROPERTY(QRect notchRightArea READ notchRightArea NOTIFY infoChanged);
	/// The height of the menu bar on this screen, whether or not it is currently hidden.
	Q_PROPERTY(qint32 menuBarHeight READ menuBarHeight NOTIFY infoChanged);
	/// The part of the screen not covered by the menu bar and the Dock.
	Q_PROPERTY(QRect visibleArea READ visibleArea NOTIFY infoChanged);
	// clang-format on
	QML_ELEMENT;

public:
	explicit MacScreen(QObject* parent = nullptr): QObject(parent) {}

	[[nodiscard]] QuickshellScreenInfo* screen() const { return this->mScreen; }
	void setScreen(QuickshellScreenInfo* screen);

	[[nodiscard]] Margins safeArea() const { return this->mSafeArea; }
	[[nodiscard]] bool hasNotch() const { return !this->mNotchLeftArea.isEmpty(); }
	[[nodiscard]] QRect notchLeftArea() const { return this->mNotchLeftArea; }
	[[nodiscard]] QRect notchRightArea() const { return this->mNotchRightArea; }
	[[nodiscard]] qint32 menuBarHeight() const { return this->mMenuBarHeight; }
	[[nodiscard]] QRect visibleArea() const { return this->mVisibleArea; }

signals:
	void screenChanged();
	void infoChanged();

private slots:
	void refresh();

private:
	QPointer<QuickshellScreenInfo> mScreen;
	QPointer<QScreen> mQScreen;
	Margins mSafeArea;
	QRect mNotchLeftArea;
	QRect mNotchRightArea;
	qint32 mMenuBarHeight = 0;
	QRect mVisibleArea;
};
