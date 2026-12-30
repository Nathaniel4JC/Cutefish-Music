import 'dart:convert';
import 'dart:typed_data';

import '../i18n.dart';

/// Frames of an ADTS (raw AAC) stream, as YouTube's HLS audio comes in, and
/// the M4A file that holds them: with an index, so players know the length
/// and seek exactly, which a bare .aac does not allow.
class AdtsTrack {
  static const _rates = [
    96000, 88200, 64000, 48000, 44100, 32000, 24000, //
    22050, 16000, 12000, 11025, 8000, 7350,
  ];
  static const _samplesPerFrame = 1024;

  final _data = BytesBuilder(copy: false);
  final _sizes = <int>[];
  int _profile = 0;
  int _rateIndex = 0;
  int _channels = 0;

  bool get isEmpty => _sizes.isEmpty;

  /// Appends one HLS segment: ID3 tags followed by ADTS frames.
  void addSegment(Uint8List bytes) {
    var at = 0;
    while (at < bytes.length) {
      if (_isId3(bytes, at)) {
        final size = (bytes[at + 6] & 0x7f) << 21 |
            (bytes[at + 7] & 0x7f) << 14 |
            (bytes[at + 8] & 0x7f) << 7 |
            (bytes[at + 9] & 0x7f);
        at += 10 + size;
        continue;
      }
      if (at + 7 > bytes.length ||
          bytes[at] != 0xff ||
          bytes[at + 1] & 0xf6 != 0xf0) {
        throw const FormatException('El segmento no es AAC');
      }
      final header = bytes[at + 1] & 1 == 1 ? 7 : 9;
      final length = (bytes[at + 3] & 3) << 11 |
          bytes[at + 4] << 3 |
          bytes[at + 5] >> 5;
      if (length <= header || at + length > bytes.length) {
        throw FormatException(tr('El segmento está cortado'));
      }
      if (_sizes.isEmpty) {
        _profile = (bytes[at + 2] >> 6) + 1;
        _rateIndex = bytes[at + 2] >> 2 & 0xf;
        _channels = (bytes[at + 2] & 1) << 2 | bytes[at + 3] >> 6;
        if (_rateIndex >= _rates.length) {
          throw const FormatException('Frecuencia desconocida');
        }
      }
      _data.add(Uint8List.sublistView(bytes, at + header, at + length));
      _sizes.add(length - header);
      at += length;
    }
  }

  static bool _isId3(Uint8List b, int at) =>
      at + 10 <= b.length &&
      b[at] == 0x49 &&
      b[at + 1] == 0x44 &&
      b[at + 2] == 0x33;

  /// The parts of the file, in order. Can be taken once.
  List<Uint8List> takeM4a() {
    final data = _data.takeBytes();
    final ftyp = _box('ftyp', [
      ascii.encode('M4A '),
      _u32([0]),
      ascii.encode('M4A mp42isom'),
    ]);
    // The index says where the audio starts, which depends on its own size.
    final offset = ftyp.length + _moov(0, data.length).length + 8;
    return [
      ftyp,
      _moov(offset, data.length),
      _u32([data.length + 8]),
      ascii.encode('mdat'),
      data,
    ];
  }

  Uint8List _moov(int dataOffset, int dataLength) {
    final rate = _rates[_rateIndex];
    final duration = _sizes.length * _samplesPerFrame;
    final bitrate = dataLength * 8 * rate ~/ duration;
    const matrix = [0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000];
    final config = _profile << 11 | _rateIndex << 7 | _channels << 3;
    final decoder = [
      0x04, 13 + 4, 0x40, 0x15, 0, 0, 0, //
      ..._u32([bitrate, bitrate]),
      0x05, 2, config >> 8, config & 0xff,
    ];
    final descriptor = [0, 1, 0, ...decoder, 0x06, 1, 2];
    final stbl = _box('stbl', [
      _box('stsd', [
        _u32([0, 1]),
        _box('mp4a', [
          _u32([0, 1, 0, 0]),
          _u16([_channels, 16, 0, 0]),
          _u32([rate << 16]),
          _box('esds', [
            _u32([0]),
            Uint8List.fromList([0x03, descriptor.length, ...descriptor]),
          ]),
        ]),
      ]),
      _box('stts', [_u32([0, 1, _sizes.length, _samplesPerFrame])]),
      _box('stsc', [_u32([0, 1, 1, _sizes.length, 1])]),
      _box('stsz', [_u32([0, 0, _sizes.length]), _u32(_sizes)]),
      _box('stco', [_u32([0, 1, dataOffset])]),
    ]);
    return _box('moov', [
      _box('mvhd', [
        _u32([0, 0, 0, rate, duration, 0x10000, 0x01000000, 0, 0]),
        _u32(matrix),
        _u32([0, 0, 0, 0, 0, 0, 2]),
      ]),
      _box('trak', [
        _box('tkhd', [
          _u32([7, 0, 0, 1, 0, duration, 0, 0, 0, 0x01000000]),
          _u32(matrix),
          _u32([0, 0]),
        ]),
        _box('mdia', [
          _box('mdhd', [_u32([0, 0, 0, rate, duration, 0x55c40000])]),
          _box('hdlr', [
            _u32([0, 0]),
            ascii.encode('soun'),
            _u32([0, 0, 0]),
            Uint8List(1),
          ]),
          _box('minf', [
            _box('smhd', [_u32([0, 0])]),
            _box('dinf', [
              _box('dref', [
                _u32([0, 1]),
                _box('url ', [_u32([1])]),
              ]),
            ]),
            stbl,
          ]),
        ]),
      ]),
    ]);
  }

  static Uint8List _box(String type, List<Uint8List> parts) {
    final box = BytesBuilder(copy: false)
      ..add(_u32([8 + parts.fold(0, (sum, part) => sum + part.length)]))
      ..add(ascii.encode(type));
    parts.forEach(box.add);
    return box.takeBytes();
  }

  static Uint8List _u32(List<int> values) {
    final data = ByteData(values.length * 4);
    for (var i = 0; i < values.length; i++) {
      data.setUint32(i * 4, values[i]);
    }
    return data.buffer.asUint8List();
  }

  static Uint8List _u16(List<int> values) {
    final data = ByteData(values.length * 2);
    for (var i = 0; i < values.length; i++) {
      data.setUint16(i * 2, values[i]);
    }
    return data.buffer.asUint8List();
  }
}
