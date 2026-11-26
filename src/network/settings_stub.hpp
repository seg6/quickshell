#pragma once

#include <qobject.h>
#include <qqmlintegration.h>
#include <qtmetamacros.h>

namespace qs::network {

///! A NetworkManager connection settings profile.
/// Only available with the NetworkManager backend. Other backends never create one.
class NMSettings: public QObject {
	Q_OBJECT;
	QML_ELEMENT;
	QML_UNCREATABLE("");

public:
	explicit NMSettings(QObject* parent = nullptr): QObject(parent) {}
};

} // namespace qs::network
