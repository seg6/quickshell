#include "blur.hpp"

#include <qobject.h>
#include <qquickwindow.h>
#include <qrect.h>
#include <qregion.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/region.hpp"
#include "../../window/proxywindow.hpp"
#include "../../window/windowinterface.hpp"
#include "../cocoa.hpp"

namespace qs::macos::blur {

BackgroundEffect* BackgroundEffect::qmlAttachedProperties(QObject* object) {
	auto* proxyWindow = qobject_cast<ProxyWindowBase*>(object);

	if (!proxyWindow) {
		if (auto* iface = qobject_cast<WindowInterface*>(object)) {
			proxyWindow = iface->proxyWindow();
		}
	}

	if (!proxyWindow) return nullptr;
	return new BackgroundEffect(proxyWindow);
}

BackgroundEffect::BackgroundEffect(ProxyWindowBase* window): QObject(window), proxyWindow(window) {
	// clang-format off
	QObject::connect(window, &ProxyWindowBase::windowConnected, this, &BackgroundEffect::apply);
	QObject::connect(window, &ProxyWindowBase::backerVisibilityChanged, this, &BackgroundEffect::apply);
	QObject::connect(window, &ProxyWindowBase::widthChanged, this, &BackgroundEffect::apply);
	QObject::connect(window, &ProxyWindowBase::heightChanged, this, &BackgroundEffect::apply);
	// clang-format on
}

void BackgroundEffect::setBlurRegion(PendingRegion* region) {
	if (region == this->mRegion) return;

	if (this->mRegion != nullptr) QObject::disconnect(this->mRegion, nullptr, this, nullptr);
	this->mRegion = region;

	if (region != nullptr) {
		// The region is a shape that moves and grows with what it follows.
		QObject::connect(region, &PendingRegion::changed, this, &BackgroundEffect::apply);
	}

	emit this->blurRegionChanged();
	this->apply();
}

void BackgroundEffect::setBlurRadius(qint32 radius) {
	if (radius == this->mRadius) return;
	this->mRadius = radius;
	emit this->blurRadiusChanged();
	this->apply();
}

void BackgroundEffect::apply() {
	if (this->proxyWindow == nullptr) return;

	auto* window = this->proxyWindow->backingWindow();
	if (window == nullptr) return;

	if (this->mRegion == nullptr || !window->isVisible()) {
		qs::macos::setBackgroundBlur(window, 0);
		return;
	}

	auto bounds = QRect(0, 0, window->width(), window->height());
	auto region = this->mRegion->applyTo(bounds);

	// A region left empty, as in `Region {}`, stands for the whole window, as
	// does one that covers it. Anything else is a shape within it.
	auto whole =
	    region.isEmpty() || (region.rectCount() == 1 && region.boundingRect().contains(bounds));
	qs::macos::setBackgroundBlur(window, this->mRadius, whole ? QRegion() : region);
}

} // namespace qs::macos::blur
