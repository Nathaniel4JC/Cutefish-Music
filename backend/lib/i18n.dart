import 'dart:io';

/// Language of the messages shown to the user. English is the default;
/// CUTEFISH_MUSIC_LANG=es selects the original Spanish messages and YouTube locale.
AppLanguage _language = AppLanguage.english;

enum AppLanguage { english, spanish }

void initI18n() {
  // CUTEFISH_MUSIC_LANG manda; si no está, el idioma del sistema, que
  // Cutefish deja en LC_ALL, LC_MESSAGES o LANG.
  final environment = Platform.environment;
  String first(String name) {
    final value = environment[name];
    return value == null || value.isEmpty ? '' : value;
  }

  final chosen = (first('CUTEFISH_MUSIC_LANG').isNotEmpty
          ? first('CUTEFISH_MUSIC_LANG')
          : first('APOLO_LANG').isNotEmpty
              ? first('APOLO_LANG')
              : first('LC_ALL').isNotEmpty
                  ? first('LC_ALL')
                  : first('LC_MESSAGES').isNotEmpty
                      ? first('LC_MESSAGES')
                      : first('LANG'))
      .toLowerCase();
  _language = chosen.startsWith('es') ? AppLanguage.spanish : AppLanguage.english;
}

AppLanguage get appLanguage => _language;
String get appLanguageCode => _language == AppLanguage.spanish ? 'es' : 'en';

const Map<String, String> _english = {
  'Método desconocido: {}': 'Unknown method: {}',
  'No se pudo guardar el archivo': 'Could not save the file',
  'Sin conexión a internet': 'No internet connection',
  'El servidor tarda demasiado en responder': 'The server is taking too long to respond',
  'No se encontró a «{}» en YouTube': 'Could not find "{}" on YouTube',
  'YouTube pide confirmar la edad': 'YouTube requires age verification',
  'YouTube pide iniciar sesión; prueba más tarde': 'YouTube requires sign-in; try again later',
  'YouTube respondió con el error {}': 'YouTube responded with error {}',
  'YouTube no dio una respuesta válida': 'YouTube returned an invalid response',
  'No se encontró stream de audio para {}': 'No audio stream found for {}',
  'No se encontró el video {}': 'Video {} not found',
  'La lista HLS está incompleta': 'HLS playlist is incomplete',
  'La canción está vacía': 'The song is empty',
  'Las cookies no tienen una sesión de Google válida':
      'The cookies do not contain a valid Google session',
  'El segmento está cortado': 'Segment is truncated',
  'Unison (Sílaba)': 'Unison (Syllable)',
  'Unison (Palabra)': 'Unison (Word)',
  'Unison (Línea)': 'Unison (Line)',
  'LRCLib (Línea)': 'LRCLib (Line)',
  'Unison (Texto)': 'Unison (Plain Text)',
  'LRCLib (Texto)': 'LRCLib (Plain Text)',
};

/// Translates a Spanish source string, optionally filling {} with [args].
String tr(String spanish, [List<Object?> args = const []]) {
  final template = _language == AppLanguage.spanish
      ? spanish
      : (_english[spanish] ?? spanish);
  var index = 0;
  return template.replaceAllMapped('{}', (_) =>
      index < args.length ? '${args[index++]}' : '{}');
}
