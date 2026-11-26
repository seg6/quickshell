#include "layershell.hpp"

#include <qobject.h>
#include <qstring.h>
#include <qtypes.h>

#include "../../../window/panelinterface.hpp"
#include "../../panel_window.hpp"

WlrLayershellCompat::WlrLayershellCompat(MacPanelWindow* panel, QObject* parent)
    : QObject(parent)
    , panel(panel) {
	// clang-format off
	QObject::connect(panel, &MacPanelWindow::levelChanged, this, &WlrLayershellCompat::layerChanged);
	QObject::connect(panel, &MacPanelWindow::keyboardFocusChanged, this, &WlrLayershellCompat::keyboardFocusChanged);
	QObject::connect(panel, &MacPanelWindow::exclusionModeChanged, this, &WlrLayershellCompat::exclusionModeChanged);
	QObject::connect(panel, &MacPanelWindow::exclusiveZoneChanged, this, &WlrLayershellCompat::exclusiveZoneChanged);
	QObject::connect(panel, &MacPanelWindow::anchorsChanged, this, &WlrLayershellCompat::anchorsChanged);
	QObject::connect(panel, &MacPanelWindow::marginsChanged, this, &WlrLayershellCompat::marginsChanged);
	// clang-format on
}

WlrLayer::Enum WlrLayershellCompat::layer() const {
	if (!this->panel) return WlrLayer::Top;

	switch (this->panel->level()) {
	case MacPanelLevel::Desktop: return WlrLayer::Background;
	case MacPanelLevel::BelowWindows: return WlrLayer::Bottom;
	case MacPanelLevel::AboveWindows: return WlrLayer::Top;
	default: return WlrLayer::Overlay;
	}
}

void WlrLayershellCompat::setLayer(WlrLayer::Enum layer) {
	if (!this->panel) return;

	switch (layer) {
	case WlrLayer::Background: this->panel->setLevel(MacPanelLevel::Desktop); break;
	case WlrLayer::Bottom: this->panel->setLevel(MacPanelLevel::BelowWindows); break;
	case WlrLayer::Top: this->panel->setLevel(MacPanelLevel::AboveWindows); break;
	case WlrLayer::Overlay: this->panel->setLevel(MacPanelLevel::Overlay); break;
	}
}

WlrKeyboardFocus::Enum WlrLayershellCompat::keyboardFocus() const {
	if (!this->panel) return WlrKeyboardFocus::None;
	return static_cast<WlrKeyboardFocus::Enum>(this->panel->keyboardFocus());
}

void WlrLayershellCompat::setKeyboardFocus(WlrKeyboardFocus::Enum focus) {
	if (this->panel) this->panel->setKeyboardFocus(static_cast<MacKeyboardFocus::Enum>(focus));
}

void WlrLayershellCompat::setNs(const QString& ns) {
	if (ns == this->mNamespace) return;
	this->mNamespace = ns;
	emit this->namespaceChanged();
}

ExclusionMode::Enum WlrLayershellCompat::exclusionMode() const {
	return this->panel ? this->panel->exclusionMode() : ExclusionMode::Auto;
}

void WlrLayershellCompat::setExclusionMode(ExclusionMode::Enum mode) {
	if (this->panel) this->panel->setExclusionMode(mode);
}

qint32 WlrLayershellCompat::exclusiveZone() const {
	return this->panel ? this->panel->exclusiveZone() : 0;
}

void WlrLayershellCompat::setExclusiveZone(qint32 zone) {
	if (this->panel) this->panel->setExclusiveZone(zone);
}

Anchors WlrLayershellCompat::anchors() const {
	return this->panel ? this->panel->anchors() : Anchors();
}

void WlrLayershellCompat::setAnchors(Anchors anchors) {
	if (this->panel) this->panel->setAnchors(anchors);
}

Margins WlrLayershellCompat::margins() const {
	return this->panel ? this->panel->margins() : Margins();
}

void WlrLayershellCompat::setMargins(Margins margins) {
	if (this->panel) this->panel->setMargins(margins);
}

WlrLayershellCompat* WlrLayershellCompat::qmlAttachedProperties(QObject* object) {
	auto* panel = MacPanelWindow::qmlAttachedProperties(object);
	if (panel == nullptr) return nullptr;
	return new WlrLayershellCompat(panel, object);
}
