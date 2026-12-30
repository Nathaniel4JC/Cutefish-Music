#include "core/mpris.h"

#include "version.h"

#include "core/player.h"

#include "base/url.h"

#include <unistd.h>

#include <cmath>
#include <cstdlib>

using namespace cutefish::base;

namespace core {

static constexpr const char* kPath = "/org/mpris/MediaPlayer2";

static int64_t microseconds(double seconds)
{
    return std::llround(seconds * 1e6);
}

static std::string trackPath(const Track* track)
{
    if (!track)
        return "/org/mpris/MediaPlayer2/TrackList/NoTrack";
    // Una ruta de D-Bus no admite el signo menos.
    return (track->isOnline() ? "/cutefish_music/online/" : "/cutefish_music/track/") + std::to_string(std::abs(track->id));
}

Mpris::Mpris(dbus::Connection* connection, Player& player)
    : m_player(player)
    , m_root(connection, kPath, "org.mpris.MediaPlayer2")
    , m_object(connection, kPath, "org.mpris.MediaPlayer2.Player")
{
    if (!connection)
        return;
    exportRoot();
    exportPlayer();
    const std::string name = "org.mpris.MediaPlayer2.cutefish_music";
    if (!connection->requestName(name))
        connection->requestName(name + ".instance" + std::to_string(getpid()));
    m_changed = player.changed.connect([this] { playerChanged(); });
    m_seeked = player.seeked.connect([this] { m_object.emitSignal("Seeked", microseconds(m_player.position())); });
}

void Mpris::exportRoot()
{
    m_root.addMethod("Raise", [this] {
        if (onRaise)
            onRaise();
    });
    m_root.addMethod("Quit", [this] {
        if (onQuit)
            onQuit();
    });
    m_root.addProperty("CanQuit", [] { return true; });
    m_root.addProperty("CanRaise", [] { return true; });
    m_root.addProperty("HasTrackList", [] { return false; });
    m_root.addProperty("Identity", [] { return std::string(version::kName); });
    m_root.addProperty("DesktopEntry", [] { return std::string("cutefish-music"); });
    m_root.addProperty("SupportedUriSchemes", [] { return std::vector<std::string> {"file"}; });
    m_root.addProperty("SupportedMimeTypes", [] {
        return std::vector<std::string> {"audio/mpeg", "audio/flac", "audio/ogg", "audio/mp4", "audio/x-wav"};
    });
    m_root.publish();
}

void Mpris::exportPlayer()
{
    const auto setPlaying = [this](bool playing) {
        if (m_player.isPlaying() != playing)
            m_player.togglePlaying();
    };
    m_object.addMethod("Next", [this] { m_player.next(); });
    m_object.addMethod("Previous", [this] { m_player.previous(); });
    m_object.addMethod("PlayPause", [this] { m_player.togglePlaying(); });
    m_object.addMethod("Play", [setPlaying] { setPlaying(true); });
    m_object.addMethod("Pause", [setPlaying] { setPlaying(false); });
    m_object.addMethod("Stop", [this, setPlaying] {
        setPlaying(false);
        m_player.seek(0);
    });
    m_object.addMethod("Seek", [this](int64_t offset) {
        const double target = m_player.position() + double(offset) / 1e6;
        // Pasarse del final es ir a la siguiente.
        if (m_player.current() && target > m_player.duration())
            m_player.next();
        else
            m_player.seek(target);
    });
    m_object.addMethod("SetPosition", [this](dbus::ObjectPath track, int64_t position) {
        const double seconds = double(position) / 1e6;
        if (m_player.current() && track.path == trackPath(m_player.current()) && seconds >= 0
            && seconds <= m_player.duration())
            m_player.seek(seconds);
    });
    m_object.addMethod("OpenUri", [this](std::string uri) {
        if (onOpen)
            onOpen(uri);
    });
    m_object.addSignal("Seeked", "x");

    const auto hasTrack = [this] { return m_player.current() != nullptr; };
    m_object.addProperty("PlaybackStatus", [this] { return status(); });
    m_object.addProperty(
            "LoopStatus",
            [this] {
                return std::string(m_player.repeat() == Repeat::One   ? "Track"
                                   : m_player.repeat() == Repeat::All ? "Playlist"
                                                                      : "None");
            },
            [this](std::string value) {
                m_player.setRepeat(value == "Track" ? Repeat::One : value == "Playlist" ? Repeat::All : Repeat::Off);
            });
    m_object.addProperty("Shuffle", [this] { return m_player.shuffle(); },
                         [this](bool shuffle) { m_player.setShuffle(shuffle); });
    m_object.addProperty("Volume", [this] { return m_player.volume(); },
                         [this](double volume) { m_player.setVolume(volume); });
    m_object.addProperty("Metadata", [this] { return metadata(); });
    m_object.addProperty("Position", [this] { return microseconds(m_player.position()); });
    m_object.addProperty("Rate", [] { return 1.0; });
    m_object.addProperty("MinimumRate", [] { return 1.0; });
    m_object.addProperty("MaximumRate", [] { return 1.0; });
    for (const char* name : {"CanGoNext", "CanGoPrevious", "CanPlay", "CanPause", "CanSeek"})
        m_object.addProperty(name, hasTrack);
    m_object.addProperty("CanControl", [] { return true; });
    m_object.publish();
}

std::string Mpris::status() const
{
    return m_player.isPlaying() ? "Playing" : m_player.current() ? "Paused" : "Stopped";
}

dbus::VariantMap Mpris::metadata() const
{
    const Track* track = m_player.current();
    dbus::VariantMap data {{"mpris:trackid", dbus::ObjectPath {trackPath(track)}}};
    if (!track)
        return data;
    data["mpris:length"] = microseconds(m_player.duration());
    data["xesam:title"] = track->title;
    data["xesam:artist"] = std::vector<std::string> {track->artist};
    data["xesam:album"] = track->album;
    data["xesam:albumArtist"] = std::vector<std::string> {track->groupArtist()};
    data["xesam:genre"] = std::vector<std::string> {track->genre};
    data["xesam:trackNumber"] = int32_t(track->number);
    if (!track->path.empty())
        data["xesam:url"] = url::fromLocalFile(track->path);
    if (track->isOnline())
        data["xesam:url"] = "https://music.youtube.com/watch?v=" + track->videoId;
    if (!track->cover.empty())
        data["mpris:artUrl"] = url::fromLocalFile(track->cover);
    return data;
}

void Mpris::playerChanged()
{
    m_object.emitPropertiesChanged({"PlaybackStatus", "LoopStatus", "Shuffle", "Volume", "Metadata", "CanGoNext",
                                    "CanGoPrevious", "CanPlay", "CanPause", "CanSeek"});
}

} // namespace core
