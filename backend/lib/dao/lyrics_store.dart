import 'dart:convert';
import 'dart:io';

import 'package:crypto/crypto.dart';

import '../dto/lyrics_dto.dart';
import '../dto/track_dto.dart';
import 'lyric_words.dart';
import 'lyrics_dao.dart';

/// Lyrics as the player shows them, kept on disk once found.
class LyricsStore {
  LyricsStore(this._dao, String? cacheDirectory)
      : _directory = cacheDirectory == null ? null : '$cacheDirectory/letras';

  final LyricsDao _dao;
  final String? _directory;

  /// Null when nobody has lyrics for the song.
  Future<Map<String, dynamic>?> find(TrackDto track) async {
    final file = _fileFor(track);
    try {
      if (file != null) {
        return jsonDecode(await file.readAsString()) as Map<String, dynamic>;
      }
    } on Exception {
      // Not saved yet, or damaged: ask for it.
    }
    final lyrics = await _dao.fetchLyrics(track);
    if (lyrics == null) return null;
    final result = lyricsJson(lyrics);
    try {
      if (file != null) {
        await file.parent.create(recursive: true);
        final part = File('${file.path}.part');
        await part.writeAsString(jsonEncode(result));
        await part.rename(file.path);
      }
    } on FileSystemException {
      // Without the copy it is only asked for again.
    }
    return result;
  }

  File? _fileFor(TrackDto track) {
    if (_directory == null) return null;
    final key = track.id.isNotEmpty
        ? track.id
        : '${track.title}\n${track.artistLine}\n${track.durationSeconds}';
    return File('$_directory/${sha1.convert(utf8.encode(key))}.json');
  }
}

/// `lines`: each with `start` and `end` in ms and its `words` as
/// `[text, start, end]`. In lyrics without times (`synced` false) all are 0,
/// and a line without words separates stanzas. A line without words in synced
/// lyrics is a long instrumental. `right` is the second singer of a duet.
Map<String, dynamic> lyricsJson(LyricsDto lyrics) {
  final synced = lyrics.sync != LyricsSyncType.none;
  final lines = <Map<String, dynamic>>[];
  for (final line in lyrics.lines) {
    final empty = line.instrumental || line.text.trim().isEmpty;
    if (synced && empty && line.durMs < LyricsDao.instrumentalGapMs) continue;
    final end = line.startMs + (line.durMs > 0 ? line.durMs : 3200);
    lines.add({
      'start': line.startMs,
      'end': synced ? end : 0,
      'words': [
        if (!empty)
          for (final word in buildTimedWords(line, end))
            [word.text, synced ? word.start : 0, synced ? word.end : 0],
      ],
      if (line.agent == 'v2') 'right': true,
    });
  }
  return {
    'synced': synced,
    'byWord': lyrics.sync == LyricsSyncType.word,
    'source': lyrics.provider.displayName.split(' (').first,
    'lines': lines,
  };
}
