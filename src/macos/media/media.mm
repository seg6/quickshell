#include "media.hpp"

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include <qdatetime.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <qobject.h>
#include <qpointer.h>
#include <qstring.h>

#include "../../core/logcat.hpp"
#include "../../core/model.hpp"

namespace qs::macos::media {

namespace {
QS_LOGGING_CATEGORY(logMedia, "quickshell.macos.media", QtWarningMsg);

struct KnownPlayer {
	const char* identity;
	const char* bundleId;
	// Name of the notification the application broadcasts on changes.
	const char* notification;
};

constexpr KnownPlayer KNOWN_PLAYERS[] = {
    {.identity = "Spotify",
		 .bundleId = "com.spotify.client",
		 .notification = "com.spotify.client.PlaybackStateChanged"},
    {.identity = "Music",
		 .bundleId = "com.apple.Music",
		 .notification = "com.apple.Music.playerInfo"},
};

// Owns the players and the system observers. Lives for the whole process.
class MediaWatcher: public QObject {
public:
	static MediaWatcher* instance() {
		static auto* instance = new MediaWatcher(); // NOLINT
		return instance;
	}

	ObjectModel<MacMediaPlayer> players {this};

	MacMediaPlayer* find(const QString& bundleId) {
		for (auto* player: this->players.valueList()) {
			if (player->desktopEntry() == bundleId) return player;
		}

		return nullptr;
	}

	void appStarted(const KnownPlayer& known) {
		auto bundleId = QString::fromUtf8(known.bundleId);
		if (this->find(bundleId)) return;

		auto* player = new MacMediaPlayer(QString::fromUtf8(known.identity), bundleId, this);
		this->players.insertObject(player);
		player->queryState();
	}

	void appStopped(const QString& bundleId) {
		if (auto* player = this->find(bundleId)) {
			this->players.removeObject(player);
			player->deleteLater();
		}
	}

private:
	MediaWatcher() {
		auto* workspace = [NSWorkspace sharedWorkspace];

		for (const auto& known: KNOWN_PLAYERS) {
			auto* bundleId = [NSString stringWithUTF8String:known.bundleId];
			if ([[NSRunningApplication runningApplicationsWithBundleIdentifier:bundleId] count] != 0) {
				this->appStarted(known);
			}

			// Broadcast by the players themselves, no permission is needed to listen.
			[[NSDistributedNotificationCenter defaultCenter]
			    addObserverForName:[NSString stringWithUTF8String:known.notification]
			                object:nil
			                 queue:[NSOperationQueue mainQueue]
			            usingBlock:^(NSNotification* notification) {
				            auto* self = MediaWatcher::instance();
				            self->appStarted(known);
				            if (auto* player = self->find(QString::fromUtf8(known.bundleId))) {
					            self->apply(player, [notification userInfo]);
				            }
			            }];
		}

		[[workspace notificationCenter]
		    addObserverForName:NSWorkspaceDidLaunchApplicationNotification
		                object:nil
		                 queue:[NSOperationQueue mainQueue]
		            usingBlock:^(NSNotification* notification) {
			            NSRunningApplication* app = [notification userInfo][NSWorkspaceApplicationKey];
			            auto bundleId = QString::fromNSString([app bundleIdentifier]);
			            for (const auto& known: KNOWN_PLAYERS) {
				            if (bundleId == known.bundleId) MediaWatcher::instance()->appStarted(known);
			            }
		            }];

		[[workspace notificationCenter]
		    addObserverForName:NSWorkspaceDidTerminateApplicationNotification
		                object:nil
		                 queue:[NSOperationQueue mainQueue]
		            usingBlock:^(NSNotification* notification) {
			            NSRunningApplication* app = [notification userInfo][NSWorkspaceApplicationKey];
			            MediaWatcher::instance()->appStopped(
			                QString::fromNSString([app bundleIdentifier])
			            );
		            }];
	}

	static QString text(NSDictionary* info, NSString* key) {
		id value = info[key];
		return [value isKindOfClass:[NSString class]] ? QString::fromNSString(value) : QString();
	}

	static qreal number(NSDictionary* info, NSString* key) {
		id value = info[key];
		return [value respondsToSelector:@selector(doubleValue)] ? [value doubleValue] : 0;
	}

	void apply(MacMediaPlayer* player, NSDictionary* info) {
		auto stateText = text(info, @"Player State");
		auto state = stateText == "Playing" ? MacMediaPlaybackState::Playing
		           : stateText == "Paused"  ? MacMediaPlaybackState::Paused
		                                    : MacMediaPlaybackState::Stopped;

		// Spotify reports the duration in milliseconds, Music in "Total Time".
		auto length = number(info, @"Duration") / 1000;
		if (length <= 0) length = number(info, @"Total Time") / 1000;

		player->update(
		    text(info, @"Name"),
		    text(info, @"Artist"),
		    text(info, @"Album"),
		    text(info, @"Artwork URL"),
		    length,
		    number(info, @"Playback Position"),
		    state
		);

		// Music does not include the position, and neither includes the artwork.
		player->queryState();
	}
};

// Runs a script off the main thread, as the target application may be slow to
// answer or macOS may be waiting on the user's permission.
void runScript(const QString& source, std::function<void(const QString&)> done) {
	auto* script = source.toNSString();
	auto callback = std::move(done);

	dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
		NSDictionary* error = nil;
		auto* result = [[[NSAppleScript alloc] initWithSource:script] executeAndReturnError:&error];
		auto output = result != nil ? QString::fromNSString([result stringValue]) : QString();

		if (error != nil) {
			qCDebug(logMedia) << "Script failed:" << QString::fromNSString([error description]).left(200);
		}

		if (callback) {
			dispatch_async(dispatch_get_main_queue(), ^{ callback(output); });
		}
	});
}

} // namespace

qreal MacMediaPlayer::position() const {
	if (this->mState != MacMediaPlaybackState::Playing || !this->baseTime.isValid()) {
		return this->basePosition;
	}

	auto elapsed = static_cast<qreal>(this->baseTime.msecsTo(QDateTime::currentDateTime())) / 1000;
	auto position = this->basePosition + elapsed;
	return this->mLength > 0 ? std::min(position, this->mLength) : position;
}

void MacMediaPlayer::update(
    const QString& title,
    const QString& artist,
    const QString& album,
    const QString& artUrl,
    qreal length,
    qreal position,
    MacMediaPlaybackState::Enum state
) {
	auto trackChanged = title != this->mTitle || artist != this->mArtist || album != this->mAlbum
	                 || length != this->mLength || (!artUrl.isEmpty() && artUrl != this->mArtUrl);

	if (title != this->mTitle || artist != this->mArtist) this->mArtUrl = artUrl;
	else if (!artUrl.isEmpty()) this->mArtUrl = artUrl;

	this->mTitle = title;
	this->mArtist = artist;
	this->mAlbum = album;
	this->mLength = length;
	this->basePosition = position;
	this->baseTime = QDateTime::currentDateTime();

	auto stateChanged = state != this->mState;
	this->mState = state;

	if (trackChanged) emit this->trackChanged();
	if (stateChanged) emit this->playbackStateChanged();
	emit this->positionChanged();
}

void MacMediaPlayer::tell(const QString& command) {
	auto source = QString("tell application id \"%1\" to %2").arg(this->mBundleId, command);
	QPointer<MacMediaPlayer> self = this;

	runScript(source, [self](const QString&) {
		if (self) self->queryState();
	});
}

void MacMediaPlayer::queryState() {
	// One round trip for everything, separated by a character titles do not contain.
	auto isSpotify = this->mBundleId == "com.spotify.client";
	auto lengthExpr =
	    isSpotify ? "((duration of current track) / 1000)" : "(duration of current track)";
	auto artExpr = isSpotify ? "(artwork url of current track)" : "\"\"";

	auto source =
	    QString(
	        "tell application id \"%1\"\n"
	        "  if not running then return \"\"\n"
	        "  set sep to (ASCII character 31)\n"
	        "  set st to (player state as text)\n"
	        "  try\n"
	        "    return st & sep & (name of current track) & sep & (artist of current track) "
	        "& sep & (album of current track) & sep & (%2 as text) & sep & "
	        "(player position as text) & sep & %3\n"
	        "  on error\n"
	        "    return st\n"
	        "  end try\n"
	        "end tell"
	    )
	        .arg(this->mBundleId, lengthExpr, artExpr);

	QPointer<MacMediaPlayer> self = this;

	runScript(source, [self](const QString& output) {
		if (!self || output.isEmpty()) return;

		auto parts = output.split(QChar(31));
		auto stateText = parts.value(0);
		auto state = stateText == "playing" ? MacMediaPlaybackState::Playing
		           : stateText == "paused"  ? MacMediaPlaybackState::Paused
		                                    : MacMediaPlaybackState::Stopped;

		// AppleScript formats numbers with the user's decimal separator.
		auto toNumber = [](QString text) { return text.replace(',', '.').toDouble(); };

		self->update(
		    parts.value(1),
		    parts.value(2),
		    parts.value(3),
		    parts.value(6),
		    toNumber(parts.value(4)),
		    toNumber(parts.value(5)),
		    state
		);
	});
}

void MacMediaPlayer::setPosition(qreal position) {
	this->tell(QString("set player position to %1").arg(std::max(position, 0.0), 0, 'f', 2));
}

void MacMediaPlayer::setPlaying(bool playing) {
	if (playing) this->play();
	else this->pause();
}

void MacMediaPlayer::play() { this->tell("play"); }
void MacMediaPlayer::pause() { this->tell("pause"); }
void MacMediaPlayer::stop() { this->tell("pause"); }
void MacMediaPlayer::togglePlaying() { this->tell("playpause"); }
void MacMediaPlayer::next() { this->tell("next track"); }
void MacMediaPlayer::previous() { this->tell("previous track"); }
void MacMediaPlayer::seek(qreal offset) { this->setPosition(this->position() + offset); }

MacMedia::MacMedia(QObject* parent): QObject(parent) { MediaWatcher::instance(); }

UntypedObjectModel* MacMedia::players() { return &MediaWatcher::instance()->players; }

} // namespace qs::macos::media
