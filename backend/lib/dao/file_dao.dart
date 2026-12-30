import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

import 'package:http/http.dart' as http;

import '../dto/stream_dto.dart';
import '../i18n.dart';
import 'adts.dart';
import 'stream_dao.dart';

/// Saves songs and covers to files. Each file appears complete or not at all.
class FileDao {
  FileDao(this._streams, this._http);

  static const _parallel = 4;
  static const _attempts = 3;
  static const _chunk = 512 * 1024;

  final StreamDao _streams;
  final http.Client _http;

  Future<void> saveAudio(ResolvedAudioDto audio, String path) async {
    if (!audio.isHls) {
      final stream = RenewingStream(audio);
      await _write(path, [
        for (var at = 0; at < audio.sizeBytes; at += _chunk)
          await _streams.fetchRenewing(
              stream, at, min(at + _chunk, audio.sizeBytes) - 1),
      ]);
      return;
    }
    final playlist = String.fromCharCodes(
        await _get(Uri.parse(audio.urlOrPath), audio.headers));
    final segments = [
      for (final line in playlist.split('\n'))
        if (line.trim().isNotEmpty && !line.startsWith('#'))
          Uri.parse(audio.urlOrPath).resolve(line.trim()),
    ];
    // Without its end, the song would be saved cut.
    if (!playlist.contains('#EXT-X-ENDLIST')) {
      throw FormatException(tr('La lista HLS está incompleta'));
    }
    final track = AdtsTrack();
    for (var i = 0; i < segments.length; i += _parallel) {
      final group = segments.skip(i).take(_parallel);
      final parts =
          await Future.wait(group.map((url) => _get(url, audio.headers)));
      parts.forEach(track.addSegment);
    }
    if (track.isEmpty) throw FormatException(tr('La canción está vacía'));
    await _write(path, track.takeM4a());
  }

  Future<void> saveCover(String url, String path) async {
    // Google's images are made at the size the URL asks for.
    final sized = url.replaceFirst(RegExp(r'=w\d+-h\d+'), '=w480-h480');
    await _write(path, [await _get(Uri.parse(sized), const {})]);
  }

  Future<Uint8List> _get(Uri url, Map<String, String> headers) async {
    for (var attempt = 1;; attempt++) {
      try {
        final answer = await _http
            .get(url, headers: headers)
            .timeout(const Duration(seconds: 20));
        if (answer.statusCode != 200) {
          throw HttpException('HTTP ${answer.statusCode}', uri: url);
        }
        return answer.bodyBytes;
      } catch (_) {
        if (attempt >= _attempts) rethrow;
        await Future<void>.delayed(Duration(milliseconds: 400 * attempt));
      }
    }
  }

  Future<void> _write(String path, List<Uint8List> parts) async {
    final partial = File('$path.part');
    await partial.parent.create(recursive: true);
    final file = await partial.open(mode: FileMode.write);
    try {
      for (final part in parts) {
        await file.writeFrom(part);
      }
    } finally {
      await file.close();
    }
    await partial.rename(path);
  }
}
