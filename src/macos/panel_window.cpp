#include "panel_window.hpp"
#include <map>

#include <qevent.h>
#include <qlist.h>
#include <qloggingcategory.h>
#include <qnamespace.h>
#include <qobject.h>
#include <qqmlengine.h>
#include <qqmllist.h>
#include <qquickwindow.h>
#include <qregion.h>
#include <qscreen.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../core/generation.hpp"
#include "../core/logcat.hpp"
#include "../core/qmlscreen.hpp"
#include "../core/region.hpp"
#include "../core/types.hpp"
#include "../window/panelinterface.hpp"
#include "../window/proxywindow.hpp"
#include "cocoa.hpp"

namespace {
QS_LOGGING_CATEGORY(logMacPanel, "quickshell.macos.panel", QtWarningMsg);
}

// macOS cannot reserve space at a screen edge, so exclusive zones are only
// honored between panels of the same engine generation, as on X11.
class MacPanelStack {
public:
	static MacPanelStack* instance() {
		static MacPanelStack* stack = nullptr; // NOLINT

		if (stack == nullptr) {
			stack = new MacPanelStack();
		}

		return stack;
	}

	[[nodiscard]] const QList<MacPanelWindow*>& panels(MacPanelWindow* panel) {
		return this->mPanels[EngineGeneration::findObjectGeneration(panel)];
	}

	void addPanel(MacPanelWindow* panel) {
		panel->knownGeneration = EngineGeneration::findObjectGeneration(panel);
		auto& panels = this->mPanels[panel->knownGeneration];
		if (!panels.contains(panel)) {
			panels.push_back(panel);
		}
	}

	void removePanel(MacPanelWindow* panel) {
		if (!panel->knownGeneration) return;

		auto& panels = this->mPanels[panel->knownGeneration];
		if (panels.removeOne(panel)) {
			if (panels.isEmpty()) {
				this->mPanels.erase(panel->knownGeneration);
				return;
			}

			// from the bottom up, update all panels
			for (auto* panel: panels) {
				panel->updateDimensions();
			}
		}
	}

	void updateLowerDimensions(MacPanelWindow* exclude) {
		if (!exclude->knownGeneration) return;
		auto& panels = this->mPanels[exclude->knownGeneration];

		// update all panels lower than the one we start from
		auto found = false;
		for (auto* panel: panels) {
			if (panel == exclude) found = true;
			else if (found) panel->updateDimensions(false);
		}
	}

private:
	std::map<EngineGeneration*, QList<MacPanelWindow*>> mPanels;
};

bool MacPanelEventFilter::eventFilter(QObject* watched, QEvent* event) {
	if (event->type() == QEvent::PlatformSurface) {
		auto* surfaceEvent = static_cast<QPlatformSurfaceEvent*>(event); // NOLINT

		if (surfaceEvent->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated) {
			emit this->surfaceCreated();
		}
	}

	return this->QObject::eventFilter(watched, event);
}

MacPanelWindow::MacPanelWindow(QObject* parent): ProxyWindowBase(parent) {
	QObject::connect(
	    &this->eventFilter,
	    &MacPanelEventFilter::surfaceCreated,
	    this,
	    &MacPanelWindow::nativeInit
	);

	this->bcExclusiveZone.setBinding([this]() -> qint32 {
		switch (this->bExclusionMode.value()) {
		case ExclusionMode::Ignore: return 0;
		case ExclusionMode::Normal: return this->bExclusiveZone;
		case ExclusionMode::Auto:
			auto edge = this->bcExclusionEdge.value();
			auto margins = this->bMargins.value();

			if (edge == Qt::TopEdge || edge == Qt::BottomEdge) {
				return this->bImplicitHeight + margins.top + margins.bottom;
			} else if (edge == Qt::LeftEdge || edge == Qt::RightEdge) {
				return this->bImplicitWidth + margins.left + margins.right;
			} else {
				return 0;
			}
		}

		return 0;
	});

	this->bcExclusionEdge.setBinding([this] { return this->bAnchors.value().exclusionEdge(); });
}

MacPanelWindow::~MacPanelWindow() {
	MacPanelStack::instance()->removePanel(this);

	if (this->window != nullptr) qs::macos::clearInputRegion(this->window);
}

void MacPanelWindow::connectWindow() {
	this->ProxyWindowBase::connectWindow();

	this->window->installEventFilter(&this->eventFilter);
	this->updateScreen();

	QObject::connect(
	    this->window,
	    &QQuickWindow::visibleChanged,
	    this,
	    &MacPanelWindow::onVisibleChanged
	);

	// Qt::Tool makes Qt create an NSPanel, see qs::macos::configurePanel.
	this->window->setFlags(this->window->flags() | Qt::Tool | Qt::FramelessWindowHint);
	this->window->setFlag(
	    Qt::WindowDoesNotAcceptFocus,
	    this->bKeyboardFocus == MacKeyboardFocus::None
	);

	if (this->window->handle() != nullptr) {
		this->nativeInit();
		this->onVisibleChanged();
	}
}

void MacPanelWindow::onPolished() {
	if (this->pendingPolish.inputMask) {
		// Qt implements QWindow::setMask on macOS by clipping the window's contents,
		// while a mask here only limits input, so it is applied natively instead.
		QRegion mask;
		if (this->mMask != nullptr) {
			mask = this->mMask->applyTo(QRect(0, 0, this->width(), this->height()));
		}

		auto transparent = this->mMask != nullptr && mask.isEmpty();
		this->window->setFlag(Qt::WindowTransparentForInput, transparent);

		qCDebug(logMacPanel) << "Input mask for" << this->window << "is" << mask.boundingRect() << "in"
		                     << mask.rectCount() << "rects, transparent:" << transparent;

		// A window that had a region and now takes no input at all has to be told
		// so again: dropping the region would otherwise leave it catching the mouse.
		if (this->mMask == nullptr || transparent)
			qs::macos::clearInputRegion(this->window, transparent);
		else qs::macos::setInputRegion(this->window, mask);

		this->pendingPolish.inputMask = false;

		// Changing flags makes Qt reapply its own idea of the window level.
		this->updateNative();
		this->updateFocus();
	}

	this->ProxyWindowBase::onPolished();
}

void MacPanelWindow::trySetWidth(qint32 implicitWidth) {
	// only update the actual size if not blocked by anchors
	if (!this->bAnchors.value().horizontalConstraint()) {
		this->ProxyWindowBase::trySetWidth(implicitWidth);
		this->updateDimensions();
	}
}

void MacPanelWindow::trySetHeight(qint32 implicitHeight) {
	// only update the actual size if not blocked by anchors
	if (!this->bAnchors.value().verticalConstraint()) {
		this->ProxyWindowBase::trySetHeight(implicitHeight);
		this->updateDimensions();
	}
}

void MacPanelWindow::setScreen(QuickshellScreenInfo* screen) {
	this->ProxyWindowBase::setScreen(screen);
	this->updateScreen();
}

void MacPanelWindow::nativeInit() {
	if (this->window == nullptr || this->window->handle() == nullptr) return;
	// Configured first: until then macOS may not let the window be where it is put.
	this->updateNative();
	this->updateDimensions();
}

void MacPanelWindow::onVisibleChanged() {
	if (this->window->isVisible()) {
		MacPanelStack::instance()->addPanel(this);
		// Showing a window makes Qt reapply its own idea of the window level.
		this->updateNative();
	} else {
		MacPanelStack::instance()->removePanel(this);
	}

	this->updateFocus();
}

void MacPanelWindow::updateNative() {
	if (this->window == nullptr || this->window->handle() == nullptr) return;

	auto level = qs::macos::PanelLevel::AboveWindows;
	switch (this->bLevel.value()) {
	case MacPanelLevel::Desktop: level = qs::macos::PanelLevel::Desktop; break;
	case MacPanelLevel::BelowWindows: level = qs::macos::PanelLevel::BelowWindows; break;
	case MacPanelLevel::AboveWindows: level = qs::macos::PanelLevel::AboveWindows; break;
	case MacPanelLevel::Overlay: level = qs::macos::PanelLevel::Overlay; break;
	case MacPanelLevel::Shield: level = qs::macos::PanelLevel::Shield; break;
	}

	qs::macos::configurePanel(
	    this->window,
	    {
	        .level = level,
	        .allSpaces = this->bAllSpaces,
	        .visibleInFullscreen = this->bVisibleInFullscreen,
	    }
	);
}

void MacPanelWindow::updateFocus() {
	if (this->window == nullptr) return;

	auto focus = this->bKeyboardFocus.value();
	auto refuses = focus == MacKeyboardFocus::None;

	if (this->window->flags().testFlag(Qt::WindowDoesNotAcceptFocus) != refuses) {
		this->window->setFlag(Qt::WindowDoesNotAcceptFocus, refuses);
		this->updateNative();
	}

	// A window that passes input through cannot take the keyboard. A panel whose
	// mask only just stopped being empty is still marked that way until its next
	// polish, which calls here again.
	auto shouldHold = focus == MacKeyboardFocus::Exclusive && this->window->isVisible()
	               && this->window->handle() != nullptr
	               && !this->window->flags().testFlag(Qt::WindowTransparentForInput);

	if (shouldHold) {
		// Asked for again even when already held, as the window may have been
		// refused the keyboard the first time.
		this->holdsFocus = true;
		qs::macos::takeFocus(this->window);
		this->window->requestActivate();
	} else if (this->holdsFocus || refuses) {
		// Also when the keyboard was never asked for: a panel that takes it on
		// demand gets it by being clicked, and would keep it after it stops
		// wanting it, leaving the application in front unable to be typed into.
		this->holdsFocus = false;
		if (qs::macos::releaseFocus(this->window)) this->window->requestUpdate();
	}
}

void MacPanelWindow::updateZone() { MacPanelStack::instance()->updateLowerDimensions(this); }

void MacPanelWindow::updateScreen() {
	auto* newScreen =
	    this->mScreen ? this->mScreen : (this->window ? this->window->screen() : nullptr);

	if (newScreen == this->mTrackedScreen) return;

	if (this->mTrackedScreen != nullptr) {
		QObject::disconnect(this->mTrackedScreen, nullptr, this, nullptr);
	}

	this->mTrackedScreen = newScreen;

	if (this->mTrackedScreen != nullptr) {
		QObject::connect(
		    this->mTrackedScreen,
		    &QScreen::geometryChanged,
		    this,
		    &MacPanelWindow::updateDimensionsSlot
		);
	}

	this->updateDimensions();
}

void MacPanelWindow::updateDimensionsSlot() { this->updateDimensions(); }

void MacPanelWindow::updateDimensions(bool propagate) {
	if (this->window == nullptr || this->window->handle() == nullptr
	    || this->mTrackedScreen == nullptr)
		return;

	auto screenGeometry = this->mTrackedScreen->geometry();

	if (this->bExclusionMode != ExclusionMode::Ignore) {
		for (auto* panel: MacPanelStack::instance()->panels(this)) {
			// we only care about windows below us
			if (panel == this) break;

			// we only care about windows in the same layer
			if (panel->bLevel != this->bLevel) continue;

			if (panel->mTrackedScreen != this->mTrackedScreen) continue;

			auto edge = panel->bcExclusionEdge.value();
			auto exclusiveZone = panel->bcExclusiveZone.value();

			screenGeometry.adjust(
			    edge == Qt::LeftEdge ? exclusiveZone : 0,
			    edge == Qt::TopEdge ? exclusiveZone : 0,
			    edge == Qt::RightEdge ? -exclusiveZone : 0,
			    edge == Qt::BottomEdge ? -exclusiveZone : 0
			);
		}
	}

	auto geometry = QRect();

	auto anchors = this->bAnchors.value();
	auto margins = this->bMargins.value();

	if (anchors.horizontalConstraint()) {
		geometry.setX(screenGeometry.x() + margins.left);
		geometry.setWidth(screenGeometry.width() - margins.left - margins.right);
	} else {
		if (anchors.mLeft) {
			geometry.setX(screenGeometry.x() + margins.left);
		} else if (anchors.mRight) {
			geometry.setX(
			    screenGeometry.x() + screenGeometry.width() - this->implicitWidth() - margins.right
			);
		} else {
			geometry.setX(screenGeometry.x() + screenGeometry.width() / 2 - this->implicitWidth() / 2);
		}

		geometry.setWidth(this->implicitWidth());
	}

	if (anchors.verticalConstraint()) {
		geometry.setY(screenGeometry.y() + margins.top);
		geometry.setHeight(screenGeometry.height() - margins.top - margins.bottom);
	} else {
		if (anchors.mTop) {
			geometry.setY(screenGeometry.y() + margins.top);
		} else if (anchors.mBottom) {
			geometry.setY(
			    screenGeometry.y() + screenGeometry.height() - this->implicitHeight() - margins.bottom
			);
		} else {
			geometry.setY(screenGeometry.y() + screenGeometry.height() / 2 - this->implicitHeight() / 2);
		}

		geometry.setHeight(this->implicitHeight());
	}

	qCDebug(logMacPanel) << "Placing" << this->window << "at" << geometry << "within"
	                     << screenGeometry << "exclusion mode" << this->bExclusionMode.value();

	this->window->setGeometry(geometry);
	if (propagate) MacPanelStack::instance()->updateLowerDimensions(this);
}

MacPanelWindow* MacPanelWindow::qmlAttachedProperties(QObject* object) {
	if (auto* obj = qobject_cast<MacPanelInterface*>(object)) {
		return obj->panel;
	} else {
		return nullptr;
	}
}

// MacPanelInterface

MacPanelInterface::MacPanelInterface(QObject* parent)
    : PanelWindowInterface(parent)
    , panel(new MacPanelWindow(this)) {
	this->connectSignals();

	// clang-format off
	QObject::connect(this->panel, &MacPanelWindow::anchorsChanged, this, &MacPanelInterface::anchorsChanged);
	QObject::connect(this->panel, &MacPanelWindow::marginsChanged, this, &MacPanelInterface::marginsChanged);
	QObject::connect(this->panel, &MacPanelWindow::exclusiveZoneChanged, this, &MacPanelInterface::exclusiveZoneChanged);
	QObject::connect(this->panel, &MacPanelWindow::exclusionModeChanged, this, &MacPanelInterface::exclusionModeChanged);
	QObject::connect(this->panel, &MacPanelWindow::levelChanged, this, &MacPanelInterface::aboveWindowsChanged);
	QObject::connect(this->panel, &MacPanelWindow::keyboardFocusChanged, this, &MacPanelInterface::focusableChanged);
	// clang-format on
}

void MacPanelInterface::onReload(QObject* oldInstance) {
	QQmlEngine::setContextForObject(this->panel, QQmlEngine::contextForObject(this));

	auto* old = qobject_cast<MacPanelInterface*>(oldInstance);
	this->panel->reload(old != nullptr ? old->panel : nullptr);
}

ProxyWindowBase* MacPanelInterface::proxyWindow() const { return this->panel; }

// NOLINTBEGIN
#define proxyPair(type, get, set)                                                                  \
	type MacPanelInterface::get() const { return this->panel->get(); }                               \
	void MacPanelInterface::set(type value) { this->panel->set(value); }

proxyPair(Anchors, anchors, setAnchors);
proxyPair(Margins, margins, setMargins);
proxyPair(qint32, exclusiveZone, setExclusiveZone);
proxyPair(ExclusionMode::Enum, exclusionMode, setExclusionMode);
proxyPair(bool, focusable, setFocusable);
proxyPair(bool, aboveWindows, setAboveWindows);

#undef proxyPair
// NOLINTEND
