#pragma once

#include <qobject.h>
#include <qpointer.h>
#include <qqmlintegration.h>
#include <qstring.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../../window/panelinterface.hpp"
#include "../../panel_window.hpp"

///! The layer of a panel, as layer-shell names them.
/// See @@WlrLayershell.layer.
namespace WlrLayer { // NOLINT
Q_NAMESPACE;
QML_ELEMENT;

enum Enum : quint8 {
	/// Below windows and desktop icons. Maps to @@Quickshell.Macos.MacPanelLevel.Desktop.
	Background = 0,
	/// Below windows. Maps to @@Quickshell.Macos.MacPanelLevel.BelowWindows.
	Bottom = 1,
	/// Above windows. Maps to @@Quickshell.Macos.MacPanelLevel.AboveWindows.
	Top = 2,
	/// Above fullscreen windows. Maps to @@Quickshell.Macos.MacPanelLevel.Overlay.
	Overlay = 3,
};
Q_ENUM_NS(Enum);

} // namespace WlrLayer

///! How a panel takes the keyboard, as layer-shell names it.
/// See @@WlrLayershell.keyboardFocus.
namespace WlrKeyboardFocus { // NOLINT
Q_NAMESPACE;
QML_ELEMENT;

enum Enum : quint8 {
	None = 0,
	Exclusive = 1,
	OnDemand = 2,
};
Q_ENUM_NS(Enum);

} // namespace WlrKeyboardFocus

///! Layer-shell properties for panels, mapped onto macOS.
/// Lets configurations written for Wayland set `WlrLayershell.layer` and
/// `WlrLayershell.keyboardFocus` on a @@Quickshell.PanelWindow. The values are
/// carried over to the attached @@Quickshell.Macos.MacPanel object.
class WlrLayershellCompat: public QObject {
	Q_OBJECT;
	// clang-format off
	Q_PROPERTY(WlrLayer::Enum layer READ layer WRITE setLayer NOTIFY layerChanged);
	Q_PROPERTY(WlrKeyboardFocus::Enum keyboardFocus READ keyboardFocus WRITE setKeyboardFocus NOTIFY keyboardFocusChanged);
	/// Kept, but macOS has no use for it.
	Q_PROPERTY(QString namespace READ ns WRITE setNs NOTIFY namespaceChanged);
	Q_PROPERTY(ExclusionMode::Enum exclusionMode READ exclusionMode WRITE setExclusionMode NOTIFY exclusionModeChanged);
	Q_PROPERTY(qint32 exclusiveZone READ exclusiveZone WRITE setExclusiveZone NOTIFY exclusiveZoneChanged);
	Q_PROPERTY(Anchors anchors READ anchors WRITE setAnchors NOTIFY anchorsChanged);
	Q_PROPERTY(Margins margins READ margins WRITE setMargins NOTIFY marginsChanged);
	// clang-format on
	QML_NAMED_ELEMENT(WlrLayershell);
	QML_UNCREATABLE("WlrLayershell is only available as an attached object on macOS");
	QML_ATTACHED(WlrLayershellCompat);

public:
	explicit WlrLayershellCompat(MacPanelWindow* panel, QObject* parent);

	[[nodiscard]] WlrLayer::Enum layer() const;
	void setLayer(WlrLayer::Enum layer);
	[[nodiscard]] WlrKeyboardFocus::Enum keyboardFocus() const;
	void setKeyboardFocus(WlrKeyboardFocus::Enum focus);
	[[nodiscard]] QString ns() const { return this->mNamespace; }
	void setNs(const QString& ns);
	[[nodiscard]] ExclusionMode::Enum exclusionMode() const;
	void setExclusionMode(ExclusionMode::Enum mode);
	[[nodiscard]] qint32 exclusiveZone() const;
	void setExclusiveZone(qint32 zone);
	[[nodiscard]] Anchors anchors() const;
	void setAnchors(Anchors anchors);
	[[nodiscard]] Margins margins() const;
	void setMargins(Margins margins);

	static WlrLayershellCompat* qmlAttachedProperties(QObject* object);

signals:
	void layerChanged();
	void keyboardFocusChanged();
	void namespaceChanged();
	void exclusionModeChanged();
	void exclusiveZoneChanged();
	void anchorsChanged();
	void marginsChanged();

private:
	QPointer<MacPanelWindow> panel;
	QString mNamespace;
};
