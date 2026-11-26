#include "blur.hpp"

#include <qobject.h>
#include <qquickwindow.h>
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
	// clang-format on
}

void BackgroundEffect::setBlurRegion(PendingRegion* region) {
	if (region == this->mRegion) return;
	this->mRegion = region;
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

	qs::macos::setBackgroundBlur(window, this->mRegion != nullptr ? this->mRadius : 0);
}

} // namespace qs::macos::blur
