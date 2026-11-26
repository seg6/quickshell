#include "view.hpp"

#include <qimage.h>
#include <qobject.h>
#include <qpainter.h>
#include <qpointer.h>
#include <qqmlinfo.h>
#include <qquickitem.h>
#include <qquickpainteditem.h>
#include <qsize.h>
#include <qstring.h>
#include <qtimer.h>

#include "../../core/qmlscreen.hpp"
#include "../cocoa.hpp"
#include "../toplevel/toplevel.hpp"

namespace qs::macos::screencopy {

ScreencopyView::ScreencopyView(QQuickItem* parent): QQuickPaintedItem(parent) {
	// Each frame is a picture taken on request, which is plenty for previews
	// and far simpler than keeping a video stream open.
	this->liveTimer.setInterval(100);
	QObject::connect(&this->liveTimer, &QTimer::timeout, this, &ScreencopyView::captureFrame);
}

void ScreencopyView::componentComplete() {
	this->QQuickPaintedItem::componentComplete();
	this->completed = true;

	if (this->mLive) this->liveTimer.start();
	this->captureFrame();
}

void ScreencopyView::paint(QPainter* painter) {
	if (this->image.isNull()) return;

	painter->setRenderHint(QPainter::SmoothPixmapTransform);
	painter->drawImage(this->boundingRect(), this->image);
}

void ScreencopyView::captureFrame() {
	if (!this->completed || this->capturing || this->mCaptureSource == nullptr) return;

	auto screenName = QString();
	quint32 windowId = 0;

	if (auto* screen = qobject_cast<QuickshellScreenInfo*>(this->mCaptureSource.data())) {
		screenName = screen->name();
	} else if (
	    auto* toplevel = qobject_cast<qs::macos::toplevel::Toplevel*>(this->mCaptureSource.data())
	)
	{
		windowId = toplevel->id;
	} else {
		qmlWarning(this) << "captureSource must be a ShellScreen or a Toplevel.";
		return;
	}

	this->capturing = true;
	QPointer<ScreencopyView> self = this;

	qs::macos::captureImage(screenName, windowId, this->mPaintCursor, [self](const QImage& frame) {
		if (!self) return;
		self->capturing = false;
		self->received(frame);
	});
}

void ScreencopyView::received(const QImage& frame) {
	if (frame.isNull()) {
		this->liveTimer.stop();

		if (!this->image.isNull()) {
			this->image = QImage();
			emit this->hasContentChanged();
			emit this->sourceSizeChanged();
			this->update();
		}

		emit this->stopped();
		return;
	}

	auto hadContent = !this->image.isNull();
	auto oldSize = this->image.size();
	this->image = frame;

	if (!hadContent) emit this->hasContentChanged();

	if (oldSize != frame.size()) {
		emit this->sourceSizeChanged();
		this->updateImplicitSize();
	}

	this->update();
}

void ScreencopyView::updateImplicitSize() {
	if (this->image.isNull() || this->mConstraintSize.isEmpty()) return;

	auto size = QSizeF(this->image.size()).scaled(this->mConstraintSize, Qt::KeepAspectRatio);
	this->setImplicitSize(size.width(), size.height());
}

void ScreencopyView::setCaptureSource(QObject* captureSource) {
	if (captureSource == this->mCaptureSource) return;
	this->mCaptureSource = captureSource;
	emit this->captureSourceChanged();

	if (this->mLive && this->completed) this->liveTimer.start();
	this->captureFrame();
}

void ScreencopyView::setPaintCursor(bool paintCursor) {
	if (paintCursor == this->mPaintCursor) return;
	this->mPaintCursor = paintCursor;
	emit this->paintCursorChanged();
}

void ScreencopyView::setLive(bool live) {
	if (live == this->mLive) return;
	this->mLive = live;

	if (live && this->completed) this->liveTimer.start();
	else if (!live) this->liveTimer.stop();

	emit this->liveChanged();
}

void ScreencopyView::setConstraintSize(QSizeF size) {
	if (size == this->mConstraintSize) return;
	this->mConstraintSize = size;
	emit this->constraintSizeChanged();
	this->updateImplicitSize();
}

} // namespace qs::macos::screencopy
