// El servicio de YouTube Music de Music (cutefish-music). Habla por la entrada y la
// salida estándar, un objeto JSON por línea:
//   {"id": 1, "method": "search", "params": {"query": "..."}}
//   {"id": 1, "result": {...}}   o   {"id": 1, "error": "motivo"}
// Las respuestas pueden llegar en otro orden. Termina al cerrarse la entrada.
import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:cutefish_music_backend/i18n.dart';
import 'package:cutefish_music_backend/service.dart';

Future<void> main(List<String> arguments) async {
  initI18n();
  final service = Service(
    cacheDirectory: arguments.isEmpty ? null : arguments.first,
    cookieFile: arguments.length < 2 ? null : arguments[1],
  );
  final lines =
      stdin.transform(utf8.decoder).transform(const LineSplitter());
  await for (final line in lines) {
    unawaited(_answer(service, line));
  }
  exit(0);
}

Future<void> _answer(Service service, String line) async {
  Object? id;
  Map<String, dynamic> answer;
  try {
    final request = jsonDecode(line) as Map<String, dynamic>;
    id = request['id'];
    final result = await service.call(request['method'] as String,
        (request['params'] as Map<String, dynamic>?) ?? const {});
    answer = {'id': id, 'result': result};
  } catch (error, trace) {
    stderr.writeln('cutefish-music-backend: $error\n$trace');
    answer = {'id': id, 'error': describeError(error)};
  }
  stdout.writeln(jsonEncode(answer));
}
