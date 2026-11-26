#pragma once

#include <qobject.h>
#include <qpointer.h>
#include <qqmlintegration.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/region.hpp"
#include "../../window/proxywindow.hpp"

namespace qs::macos::blur {

///! Background blur for a window.
/// The counterpart of @@Quickshell.Wayland.BackgroundEffect, used the same way as
/// an attached object of any Quickshell window whose color is not opaque:
///
/// ```qml
/// PanelWindow {
///   color: "#80000000"
///   BackgroundEffect.blurRegion: Region {}
/// }
/// ```
///
/// macOS blurs behind a whole window or not at all, so the shape of the region is
/// not used: any region turns the blur on and null turns it off.
class BackgroundEffect: public QObject {
	Q_OBJECT;
	// clang-format off
	/// Set to a region to blur what is behind the window, or to null to remove the blur.
	Q_PROPERTY(PendingRegion* blurRegion READ blurRegion WRITE setBlurRegion NOTIFY blurRegionChanged);
	/// How strong the blur is. Defaults to 30.
	Q_PROPERTY(qint32 blurRadius READ blurRadius WRITE setBlurRadius NOTIFY blurRadiusChanged);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("BackgroundEffect can only be used as an attached object.");
	QML_ATTACHED(BackgroundEffect);

public:
	explicit BackgroundEffect(ProxyWindowBase* window);

	[[nodiscard]] PendingRegion* blurRegion() const { return this->mRegion; }
	void setBlurRegion(PendingRegion* region);

	[[nodiscard]] qint32 blurRadius() const { return this->mRadius; }
	void setBlurRadius(qint32 radius);

	static BackgroundEffect* qmlAttachedProperties(QObject* object);

signals:
	void blurRegionChanged();
	void blurRadiusChanged();

private slots:
	void apply();

private:
	QPointer<ProxyWindowBase> proxyWindow;
	QPointer<PendingRegion> mRegion;
	qint32 mRadius = 30;
};

} // namespace qs::macos::blur
