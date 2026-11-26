#pragma once

#include <qdatetime.h>
#include <qobject.h>
#include <qqmlintegration.h>
#include <qstring.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/doc.hpp"
#include "../../core/model.hpp"

namespace qs::macos::media {

///! Playback state of a @@MacMediaPlayer.
/// Uses the same values as @@Quickshell.Services.Mpris.MprisPlaybackState.
namespace MacMediaPlaybackState { // NOLINT
Q_NAMESPACE;
QML_ELEMENT;

enum Enum : quint8 {
	Stopped = 0,
	Playing = 1,
	Paused = 2,
};
Q_ENUM_NS(Enum);

} // namespace MacMediaPlaybackState

///! A media player application.
/// Mirrors the parts of @@Quickshell.Services.Mpris.MprisPlayer that Spotify and
/// Music expose on macOS.
///
/// Track changes arrive as notifications the applications broadcast. Controlling a
/// player, and reading its state before the first change, goes through AppleScript,
/// for which macOS asks the user's permission once per application.
class MacMediaPlayer: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The name of the application, such as "Spotify".
	Q_PROPERTY(QString identity READ identity CONSTANT);
	/// The bundle identifier of the application, which matches @@Quickshell.DesktopEntry.id.
	Q_PROPERTY(QString desktopEntry READ desktopEntry CONSTANT);
	Q_PROPERTY(QString trackTitle READ trackTitle NOTIFY trackChanged);
	Q_PROPERTY(QString trackArtist READ trackArtist NOTIFY trackChanged);
	Q_PROPERTY(QString trackAlbum READ trackAlbum NOTIFY trackChanged);
	/// Address of the track's artwork. Empty if the application does not provide one.
	Q_PROPERTY(QString trackArtUrl READ trackArtUrl NOTIFY trackChanged);
	/// Length of the track in seconds, or 0 if unknown.
	Q_PROPERTY(qreal length READ length NOTIFY trackChanged);
	Q_PROPERTY(bool lengthSupported READ lengthSupported NOTIFY trackChanged);
	/// Position in the track in seconds. Setting this property seeks.
	///
	/// As with MprisPlayer, the position is worked out when read and does not
	/// update by itself. Emit @@positionChanged(s) on a timer to follow it.
	Q_PROPERTY(qreal position READ position WRITE setPosition NOTIFY positionChanged);
	Q_PROPERTY(bool positionSupported READ supported CONSTANT);
	Q_PROPERTY(qs::macos::media::MacMediaPlaybackState::Enum playbackState READ playbackState NOTIFY playbackStateChanged);
	/// If the player is currently playing. Setting this property plays or pauses.
	Q_PROPERTY(bool isPlaying READ isPlaying WRITE setPlaying NOTIFY playbackStateChanged);
	Q_PROPERTY(bool canControl READ supported CONSTANT);
	Q_PROPERTY(bool canPlay READ supported CONSTANT);
	Q_PROPERTY(bool canPause READ supported CONSTANT);
	Q_PROPERTY(bool canTogglePlaying READ supported CONSTANT);
	Q_PROPERTY(bool canSeek READ supported CONSTANT);
	Q_PROPERTY(bool canGoNext READ supported CONSTANT);
	Q_PROPERTY(bool canGoPrevious READ supported CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("MacMediaPlayer objects are created by MacMedia");

public:
	explicit MacMediaPlayer(QString identity, QString bundleId, QObject* parent)
	    : QObject(parent)
	    , mIdentity(std::move(identity))
	    , mBundleId(std::move(bundleId)) {}

	[[nodiscard]] QString identity() const { return this->mIdentity; }
	[[nodiscard]] QString desktopEntry() const { return this->mBundleId; }
	[[nodiscard]] QString trackTitle() const { return this->mTitle; }
	[[nodiscard]] QString trackArtist() const { return this->mArtist; }
	[[nodiscard]] QString trackAlbum() const { return this->mAlbum; }
	[[nodiscard]] QString trackArtUrl() const { return this->mArtUrl; }
	[[nodiscard]] qreal length() const { return this->mLength; }
	[[nodiscard]] bool lengthSupported() const { return this->mLength > 0; }
	[[nodiscard]] bool supported() const { return true; } // NOLINT

	[[nodiscard]] qreal position() const;
	void setPosition(qreal position);

	[[nodiscard]] MacMediaPlaybackState::Enum playbackState() const { return this->mState; }
	[[nodiscard]] bool isPlaying() const { return this->mState == MacMediaPlaybackState::Playing; }
	void setPlaying(bool playing);

	Q_INVOKABLE void play();
	Q_INVOKABLE void pause();
	Q_INVOKABLE void stop();
	Q_INVOKABLE void togglePlaying();
	Q_INVOKABLE void next();
	Q_INVOKABLE void previous();
	/// Move the position by the given number of seconds.
	Q_INVOKABLE void seek(qreal offset);

	// Applies a state reported by the application.
	void update(
	    const QString& title,
	    const QString& artist,
	    const QString& album,
	    const QString& artUrl,
	    qreal length,
	    qreal position,
	    MacMediaPlaybackState::Enum state
	);

	// Asks the application for its current state.
	void queryState();

signals:
	void trackChanged();
	void positionChanged();
	void playbackStateChanged();

private:
	void tell(const QString& command);

	QString mIdentity;
	QString mBundleId;
	QString mTitle;
	QString mArtist;
	QString mAlbum;
	QString mArtUrl;
	qreal mLength = 0;
	qreal basePosition = 0;
	QDateTime baseTime;
	MacMediaPlaybackState::Enum mState = MacMediaPlaybackState::Stopped;
};

///! Media players on macOS.
/// The counterpart of @@Quickshell.Services.Mpris.Mpris. macOS has no public way
/// to see what any application is playing, so this covers the players that
/// broadcast it themselves: Spotify and Music.
class MacMedia: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The supported players that are currently running.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::macos::media::MacMediaPlayer>*);
	Q_PROPERTY(UntypedObjectModel* players READ players CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_SINGLETON;

public:
	explicit MacMedia(QObject* parent = nullptr);

	[[nodiscard]] UntypedObjectModel* players();
};

} // namespace qs::macos::media
