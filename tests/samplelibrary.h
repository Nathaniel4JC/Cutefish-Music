#pragma once

#include "core/library.h"

namespace core {

// Música inventada para probar las pantallas sin leer archivos.
class SampleLibrary : public Library
{
public:
    explicit SampleLibrary(bool filled = true);

    const std::vector<Track>& tracks() const override { return m_tracks; }
    const std::vector<Playlist>& playlists() const override { return m_playlists; }
    std::vector<TrackId> recentlyAdded() const override;

    void saveOnline(const std::vector<TrackId>&) override {}
    void setOffline(const std::vector<TrackId>&, bool) override {}
    void setDownloaded(TrackId, const std::string&) override {}

    PlaylistId createPlaylist(const std::string& name, const std::vector<TrackId>& tracks) override;
    void renamePlaylist(PlaylistId id, const std::string& name) override;
    void removePlaylist(PlaylistId id) override;
    size_t addToPlaylist(PlaylistId id, const std::vector<TrackId>& tracks) override;
    void removeFromPlaylist(PlaylistId id, const std::vector<TrackId>& tracks) override;

    void import(const std::vector<std::string>&) override {}
    void rescan(bool) override {}
    bool isImporting() const override { return false; }
    const std::vector<std::string>& folders() const override { return m_folders; }
    void removeFolder(const std::string&) override {}
    void removeTracks(const std::vector<TrackId>&) override {}

protected:
    const Track* ownTrack(TrackId id) const override;
    const Track* savedTrack(const std::string&) const override { return nullptr; }
    void storeCover(const std::string&, const std::string&) override {}
    void storeLiked(TrackId id, bool liked) override;

private:
    std::vector<Track> m_tracks;
    std::vector<Playlist> m_playlists;
    std::vector<std::string> m_folders;
};

} // namespace core
