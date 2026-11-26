#pragma once

#include <qimage.h>
#include <qobject.h>
#include <qpainter.h>
#include <qpointer.h>
#include <qqmlintegration.h>
#include <qquickpainteditem.h>
#include <qsize.h>
#include <qtimer.h>
#include <qtmetamacros.h>

namespace qs::macos::screencopy {

///! Displays a video stream from other windows or a monitor.
/// The counterpart of @@Quickshell.Wayland.ScreencopyView.
///
/// macOS only lets an application see the screen once the user allowed it in
/// System Settings under Privacy & Security, Screen & System Audio Recording.
/// Until then nothing is shown and @@stopped(s) is emitted.
class ScreencopyView: public QQuickPaintedItem {
	Q_OBJECT;
	// clang-format off
	/// The object to capture: a @@Quickshell.ShellScreen or a @@Toplevel.
	Q_PROPERTY(QObject* captureSource READ captureSource WRITE setCaptureSource NOTIFY captureSourceChanged);
	/// If the mouse cursor is part of the picture. Defaults to true.
	Q_PROPERTY(bool paintCursor READ paintCursor WRITE setPaintCursor NOTIFY paintCursorChanged);
	/// If the picture keeps updating. Defaults to false, where only @@captureFrame()
	/// takes a new picture.
	Q_PROPERTY(bool live READ live WRITE setLive NOTIFY liveChanged);
	/// If there is a picture to show.
	Q_PROPERTY(bool hasContent READ hasContent NOTIFY hasContentChanged);
	/// The size of the picture in pixels.
	Q_PROPERTY(QSize sourceSize READ sourceSize NOTIFY sourceSizeChanged);
	/// If set, the item sizes itself to the picture, scaled to fit inside this size.
	Q_PROPERTY(QSizeF constraintSize READ constraintSize WRITE setConstraintSize NOTIFY constraintSizeChanged);
	// clang-format on
	QML_ELEMENT;

public:
	explicit ScreencopyView(QQuickItem* parent = nullptr);

	void componentComplete() override;
	void paint(QPainter* painter) override;

	/// Take one picture of the source now.
	Q_INVOKABLE void captureFrame();

	[[nodiscard]] QObject* captureSource() const { return this->mCaptureSource; }
	void setCaptureSource(QObject* captureSource);

	[[nodiscard]] bool paintCursor() const { return this->mPaintCursor; }
	void setPaintCursor(bool paintCursor);

	[[nodiscard]] bool live() const { return this->mLive; }
	void setLive(bool live);

	[[nodiscard]] bool hasContent() const { return !this->image.isNull(); }
	[[nodiscard]] QSize sourceSize() const { return this->image.size(); }

	[[nodiscard]] QSizeF constraintSize() const { return this->mConstraintSize; }
	void setConstraintSize(QSizeF size);

signals:
	/// The source could not be captured, or went away.
	void stopped();
	void captureSourceChanged();
	void paintCursorChanged();
	void liveChanged();
	void hasContentChanged();
	void sourceSizeChanged();
	void constraintSizeChanged();

private:
	void received(const QImage& frame);
	void updateImplicitSize();

	QPointer<QObject> mCaptureSource;
	bool mPaintCursor = true;
	bool mLive = false;
	bool completed = false;
	bool capturing = false;
	QSizeF mConstraintSize;
	QImage image;
	QTimer liveTimer;
};

} // namespace qs::macos::screencopy
