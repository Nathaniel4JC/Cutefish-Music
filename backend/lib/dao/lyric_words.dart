import 'dart:math' as math;

import '../dto/lyrics_dto.dart';

typedef TimedWord = ({String text, int start, int end});

/// The words of a line and when each is sung, estimated when the lyrics only
/// time the line (from Apolo Music's lyric_video_stage.dart).
List<TimedWord> buildTimedWords(LyricLineDto line, int lineEndMs) {
  final main = line.parts
      .where((p) => !p.isBackground && p.text.isNotEmpty)
      .toList();

  if (main.isNotEmpty) {
    final out = <TimedWord>[];
    final buf = StringBuffer();
    int? start;
    var end = 0;
    for (var i = 0; i < main.length; i++) {
      final p = main[i];
      start ??= p.startMs;
      buf.write(p.text);
      end = math.max(end, p.endMs);
      final boundary = p.text.endsWith(' ') ||
          i == main.length - 1 ||
          main[i + 1].text.startsWith(' ');
      if (boundary) {
        final w = buf.toString().trim();
        if (w.isNotEmpty) out.add((text: w, start: start, end: end));
        buf.clear();
        start = null;
        end = 0;
      }
    }
    return out;
  }

  final words = line.text
      .trim()
      .split(RegExp(r'\s+'))
      .where((w) => w.isNotEmpty)
      .toList();
  if (words.isEmpty) return const [];

  // Estimated word timing (no real word sync available): time is split by
  // SYLLABLES — how people actually sing — plus a short pause after commas,
  // inside a natural singing window (~4.5 syllables/s, never past 90 % of
  // the line so the last word finishes before the next line starts).
  final lineDur = math.max(600, lineEndMs - line.startMs);
  final weights = [for (final w in words) _wordWeight(w)];
  final totalWeight = weights.fold<double>(0, (a, b) => a + b);
  final reveal = math.min(lineDur * 0.9, totalWeight * 220.0 + 250.0);
  final out = <TimedWord>[];
  var cursor = line.startMs.toDouble();
  for (var i = 0; i < words.length; i++) {
    final dur = reveal * weights[i] / totalWeight;
    out.add(
        (text: words[i], start: cursor.round(), end: (cursor + dur).round()));
    cursor += dur;
  }
  return out;
}

final RegExp _vowelGroups = RegExp(r'[aeiouyáéíóúüàèìòùâêîôû]+', caseSensitive: false);

/// Syllable estimate (vowel groups) + pause weight for trailing punctuation.
double _wordWeight(String word) {
  final syllables = math.max(1, _vowelGroups.allMatches(word).length);
  final pause = RegExp(r'[,;:]$').hasMatch(word)
      ? 0.6
      : (RegExp(r'[.!?…]$').hasMatch(word) ? 0.9 : 0.0);
  return syllables + pause;
}
