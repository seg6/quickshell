#include "screen.hpp"

#include <qobject.h>
#include <qrect.h>
#include <qscreen.h>

#include "../core/qmlscreen.hpp"
#include "cocoa.hpp"

void MacScreen::setScreen(QuickshellScreenInfo* screen) {
	if (screen == this->mScreen) return;

	if (this->mQScreen != nullptr) QObject::disconnect(this->mQScreen, nullptr, this, nullptr);

	this->mScreen = screen;
	this->mQScreen = screen ? screen->screen : nullptr;

	if (this->mQScreen != nullptr) {
		// clang-format off
		QObject::connect(this->mQScreen, &QScreen::geometryChanged, this, &MacScreen::refresh);
		QObject::connect(this->mQScreen, &QScreen::availableGeometryChanged, this, &MacScreen::refresh);
		// clang-format on
	}

	emit this->screenChanged();
	this->refresh();
}

void MacScreen::refresh() {
	auto info = qs::macos::screenInfo(this->mQScreen);
	auto origin = this->mQScreen ? this->mQScreen->geometry().topLeft() : QPoint();

	auto relative = [&](QRect rect) { return rect.isEmpty() ? QRect() : rect.translated(-origin); };

	this->mSafeArea.left = info.safeArea.left();
	this->mSafeArea.right = info.safeArea.right();
	this->mSafeArea.top = info.safeArea.top();
	this->mSafeArea.bottom = info.safeArea.bottom();
	this->mNotchLeftArea = relative(info.notchLeftArea);
	this->mNotchRightArea = relative(info.notchRightArea);
	this->mMenuBarHeight = info.menuBarHeight;
	this->mVisibleArea = relative(info.visibleGeometry);

	emit this->infoChanged();
}
