import 'dart:async';
import 'dart:io';

import 'package:http/http.dart' as http;

import 'dao/audio_proxy_dao.dart';
import 'dao/catalog_dao.dart';
import 'dao/file_dao.dart';
import 'dao/innertube_dao.dart';
import 'dao/lyrics_dao.dart';
import 'dao/lyrics_store.dart';
import 'dao/stream_dao.dart';
import 'dao/ytm_dao.dart';
import 'dto/stream_dto.dart';
import 'i18n.dart';
import 'dto/track_dto.dart';

/// Lo que el reproductor puede pedir. Cada método recibe y devuelve JSON.
class Service {
  Service({String? cacheDirectory, String? cookieFile})
      : this._(InnerTubeDao(cacheDirectory: cacheDirectory), cacheDirectory,
            cookieFile);

  Service._(InnerTubeDao api, String? cacheDirectory, this._cookieFile)
      : _api = api,
        _ytm = YtmDao(api),
        _streams = StreamDao(api) {
    _loadCookies();
    _catalog = CatalogDao(_ytm);
    _files = FileDao(_streams, api.httpClient);
    _lyrics = LyricsStore(
        LyricsDao(_ytm, client: api.httpClient), cacheDirectory);
    _streams.substituteSearch = (query) => _ytm.searchTracks(query);
    _proxy = AudioProxyDao(_streams);
  }

  final InnerTubeDao _api;
  final String? _cookieFile;
  final YtmDao _ytm;
  final StreamDao _streams;
  late final CatalogDao _catalog;
  late final AudioProxyDao _proxy;
  late final FileDao _files;
  late final LyricsStore _lyrics;

  Future<Map<String, dynamic>> call(
      String method, Map<String, dynamic> params) async {
    switch (method) {
      case 'search':
        return _search(params['query'] as String, params['kind'] as String?);
      case 'artist':
        return _artist(await _catalog.artist(
            id: params['id'] as String?, name: params['name'] as String?));
      case 'artistSongs':
        return _tracks(await _catalog.songs(
            id: params['id'] as String?, name: params['name'] as String?));
      case 'collection':
        return _collection(await _ytm.fetchCollection(params['id'] as String,
            isAlbum: params['kind'] == TargetKind.album.name));
      case 'suggest':
        final found = await _ytm.suggestions(params['query'] as String);
        return {
          'texts': [for (final suggestion in found) suggestion.text],
        };
      case 'lyrics':
        return await _lyrics.find(TrackDto.fromJson(params)) ?? const {};
      case 'stream':
        return _stream(TrackDto.fromJson(params));
      case 'download':
        final track = TrackDto.fromJson(params);
        await _files.saveAudio(
            await _resolve(track), params['path'] as String);
        // Para que una descargada también tenga letra sin conexión.
        _lyrics.find(track).ignore();
        return const {};
      case 'cover':
        await _files.saveCover(
            params['url'] as String, params['path'] as String);
        return const {};
      case 'authStatus':
        return {'signedIn': _api.isSignedIn};
      case 'signIn':
        return _signIn(params['cookie'] as String);
      case 'signOut':
        _api.signOut();
        _deleteCookies();
        return {'signedIn': false};
      case 'library':
        return _library();
      default:
        throw ArgumentError(tr('Método desconocido: {}', [method]));
    }
  }

  /// Canciones, o tarjetas de `album`, `artist` o `playlist`.
  Future<Map<String, dynamic>> _search(String query, String? kind) async {
    final filter = switch (kind) {
      'album' => SearchFilter.albums,
      'artist' => SearchFilter.artists,
      'playlist' => SearchFilter.playlists,
      _ => null,
    };
    if (filter != null) {
      return {'cards': _cards(await _ytm.searchCards(query, filter: filter))};
    }
    return _tracks((await _ytm.searchTracksPaged(query, maxPages: 2)).items);
  }

  static Map<String, dynamic> _tracks(List<TrackDto> tracks) => {
        'tracks': [for (final track in tracks) track.toJson()],
      };

  static List<Map<String, dynamic>> _cards(List<CardDto> cards) => [
        for (final card in cards)
          // Las canciones sueltas no son una página que abrir.
          if (card.target.kind != TargetKind.song && card.target.id != null)
            {
              'kind': card.target.kind.name,
              'id': card.target.id,
              'title': card.title.trim(),
              'subtitle': card.subtitle.trim(),
              'thumbs': [for (final thumb in card.thumbs) thumb.toJson()],
            },
      ];

  static Map<String, dynamic> _artist(ArtistPageDto page) => {
        'id': page.id,
        'name': page.name,
        if (page.subscribersText != null) 'subscribers': page.subscribersText,
        'thumbs': [for (final thumb in page.banner) thumb.toJson()],
        ..._tracks(CatalogDao.ownSongs(page)),
        'albums': _cards([...page.albums, ...page.singles]),
        'playlists': _cards(page.playlists),
        'similar': _cards(page.similar),
      };

  static Map<String, dynamic> _collection(CollectionDto page) => {
        'title': page.title.trim(),
        'subtitle': page.subtitle.trim(),
        'artists': [for (final artist in page.artists) artist.toJson()],
        'thumbs': [for (final thumb in page.thumbs) thumb.toJson()],
        ..._tracks(page.tracks),
      };

  /// La dirección de donde el reproductor puede leer el audio.
  Future<Map<String, dynamic>> _stream(TrackDto track) async {
    // mpv lee la lista HLS directamente; un archivo va por el proxy, que lo
    // pide a trozos.
    final audio = await _resolve(track);
    final url =
        audio.isHls ? audio.urlOrPath : (await _proxy.register(audio)).toString();
    return {'url': url};
  }

  /// HLS primero: a algunos equipos YouTube solo les deja leer el primer MiB
  /// del archivo progresivo.
  Future<ResolvedAudioDto> _resolve(TrackDto track) =>
      _streams.resolveAudio(track.id, preferHls: true, track: track);

  // ------------------------------------------------------------ Cuenta

  /// Limpia el texto de cookies que llega de la interfaz: un par `nombre=valor`
  /// por `;`, sin saltos de línea.
  static String _cleanCookie(String raw) {
    final parts = raw.split(';');
    final kept = <String>[];
    for (final part in parts) {
      final piece = part.trim();
      final eq = piece.indexOf('=');
      if (eq > 0) kept.add(piece);
    }
    return kept.join('; ');
  }

  void _loadCookies() {
    final path = _cookieFile;
    if (path == null || path.isEmpty) return;
    try {
      final file = File(path);
      if (!file.existsSync()) return;
      final cookie = file.readAsStringSync().trim();
      if (cookie.isNotEmpty) _api.setSession(cookie: cookie);
    } catch (_) {}
  }

  void _saveCookies(String cookie) {
    final path = _cookieFile;
    if (path == null || path.isEmpty) return;
    try {
      final file = File(path);
      file.parent.createSync(recursive: true);
      file.writeAsStringSync(cookie);
      Process.runSync('chmod', ['600', path]);
    } catch (_) {}
  }

  void _deleteCookies() {
    final path = _cookieFile;
    if (path == null || path.isEmpty) return;
    try {
      final file = File(path);
      if (file.existsSync()) file.deleteSync();
    } catch (_) {}
  }

  Future<Map<String, dynamic>> _signIn(String raw) async {
    final cookie = _cleanCookie(raw);
    if (!cookie.contains('SAPISID=')) {
      throw ArgumentError(
          tr('Las cookies no tienen una sesión de Google válida'));
    }
    _api.setSession(cookie: cookie);
    try {
      // La biblioteca solo responde con una sesión válida.
      await _ytm.fetchLibrary();
    } catch (error) {
      _api.signOut();
      rethrow;
    }
    _saveCookies(cookie);
    return {'signedIn': true};
  }

  Future<Map<String, dynamic>> _library() async {
    if (!_api.isSignedIn) {
      return {'cards': const <Map<String, dynamic>>[], 'tracks': const <Map<String, dynamic>>[]};
    }
    final found = await _ytm.fetchLibrary();
    return {
      'cards': _cards(found.cards),
      'tracks': _tracks(found.tracks),
    };
  }
}

/// El motivo de un fallo, para mostrárselo al usuario.
String describeError(Object error) => switch (error) {
      FileSystemException() => tr('No se pudo guardar el archivo'),
      SocketException() || http.ClientException() => tr('Sin conexión a internet'),
      TimeoutException() => tr('El servidor tarda demasiado en responder'),
      ArtistNotFoundException(:final name) =>
        tr('No se encontró a «{}» en YouTube', [name]),
      StreamRefusedException(isAgeGate: true) =>
        tr('YouTube pide confirmar la edad'),
      StreamRefusedException(isBotCheck: true) =>
        tr('YouTube pide iniciar sesión; prueba más tarde'),
      StreamRefusedException(:final reason) when reason.isNotEmpty => reason,
      InnerTubeHttpException(:final status) =>
        tr('YouTube respondió con el error {}', [status]),
      ArgumentError(:final message) when message is String => message,
      _ => tr('YouTube no dio una respuesta válida'),
    
};
