import '../dto/track_dto.dart';
import 'ytm_dao.dart';

/// No hay en YouTube un artista con ese nombre.
class ArtistNotFoundException implements Exception {
  const ArtistNotFoundException(this.name);

  final String name;

  @override
  String toString() => 'ArtistNotFoundException: $name';
}

/// El canal de un artista y todos sus temas. Recuerda lo ya pedido: la página
/// del artista y la cola usan lo mismo.
class CatalogDao {
  CatalogDao(this._ytm);

  static const _maximumAlbums = 12;
  static const _parallel = 4;

  final YtmDao _ytm;
  final _ids = <String, Future<String>>{};
  final _pages = <String, Future<ArtistPageDto>>{};
  final _songs = <String, Future<List<TrackDto>>>{};

  /// Por su identificador o, si no se conoce, por su nombre.
  Future<ArtistPageDto> artist({String? id, String? name}) async {
    final known = id == null || id.isEmpty ? await _find(name ?? '') : id;
    return _once(_pages, known, () => _ytm.fetchArtist(known));
  }

  /// Las más escuchadas y después las de sus discos, sin repetir versiones.
  Future<List<TrackDto>> songs({String? id, String? name}) async {
    final page = await artist(id: id, name: name);
    return _once(_songs, page.id, () => _collect(page));
  }

  /// Las canciones de la portada del canal que son del artista: YouTube mezcla
  /// vídeos que sube otra gente.
  static List<TrackDto> ownSongs(ArtistPageDto page) =>
      [for (final track in page.topSongs) if (_isBy(track, page)) track];

  static bool _isBy(TrackDto track, ArtistPageDto page) =>
      track.artists.isEmpty ||
      track.artists.any((artist) =>
          artist.id == page.id || _plain(artist.name) == _plain(page.name));

  Future<String> _find(String name) {
    final wanted = _plain(name);
    return _once(_ids, wanted, () async {
      if (wanted.isEmpty) throw ArtistNotFoundException(name);
      final found = await _ytm.searchCards(name, filter: SearchFilter.artists);
      for (final card in found) {
        final id = card.target.id;
        if (card.target.kind == TargetKind.artist &&
            id != null &&
            _plain(card.title) == wanted) {
          return id;
        }
      }
      throw ArtistNotFoundException(name);
    });
  }

  Future<List<TrackDto>> _collect(ArtistPageDto page) async {
    final albums = [...page.albums, ...page.singles]
        .where((card) => card.target.kind == TargetKind.album)
        .take(_maximumAlbums)
        .toList();
    final songs = ownSongs(page);
    for (var i = 0; i < albums.length; i += _parallel) {
      final found = await Future.wait([
        for (final card in albums.skip(i).take(_parallel)) _albumSongs(card),
      ]);
      for (final tracks in found) {
        // En las recopilaciones hay otros artistas.
        songs.addAll(tracks.where((track) => _isBy(track, page)));
      }
    }
    // En el lugar de la primera, pero con duración: la portada no la trae.
    final unique = <String, TrackDto>{};
    for (final track in songs) {
      final key = _songKey(track.title, page.name);
      final before = unique[key];
      if (before == null ||
          (before.durationSeconds == null && track.durationSeconds != null)) {
        unique[key] = track;
      }
    }
    return unique.values.toList();
  }

  /// Un disco que falla no deja al artista sin los demás.
  Future<List<TrackDto>> _albumSongs(CardDto card) async {
    try {
      return (await _ytm.fetchCollection(card.target.id!, isAlbum: true)).tracks;
    } catch (_) {
      return const [];
    }
  }

  /// Un fallo no se recuerda, para poder reintentar.
  static Future<T> _once<T>(
      Map<String, Future<T>> known, String key, Future<T> Function() ask) {
    return known[key] ??= ask().onError((Object error, StackTrace trace) {
      known.remove(key);
      return Future<T>.error(error, trace);
    });
  }

  static const _accents = {
    'á': 'a', 'à': 'a', 'ä': 'a', 'â': 'a', 'ã': 'a', 'é': 'e', 'è': 'e', //
    'ë': 'e', 'ê': 'e', 'í': 'i', 'ì': 'i', 'ï': 'i', 'î': 'i', 'ó': 'o',
    'ò': 'o', 'ö': 'o', 'ô': 'o', 'õ': 'o', 'ú': 'u', 'ù': 'u', 'ü': 'u',
    'û': 'u', 'ñ': 'n', 'ç': 'c',
  };

  /// Minúsculas, sin acentos ni signos.
  static String _plain(String text) => text
      .toLowerCase()
      .split('')
      .map((letter) => _accents[letter] ?? letter)
      .join()
      .replaceAll(RegExp(r'[^\p{L}\p{N}]+', unicode: true), ' ')
      .trim();

  /// Igual para "Tema", "Tema (Remasterizado 2007)" y "Artista - Tema".
  static String _songKey(String title, String artist) {
    final bare = _plain(title.replaceAll(RegExp(r'\(.*?\)|\[.*?\]'), ' '));
    final prefix = '${_plain(artist)} ';
    final key = bare.startsWith(prefix) && title.contains(RegExp('[-–|]'))
        ? bare.substring(prefix.length)
        : bare;
    return key.isEmpty ? title : key;
  }
}
