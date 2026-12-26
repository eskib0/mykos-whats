# MyKOS-Whats — WhatsApp Web para Linux y Windows

Aplicación nativa de Qt6 que envuelve WhatsApp Web con bloqueo local y personalización. Se empaqueta como `.deb` para Linux y como instalador `.exe` para Windows.

## 🚀 Características

- **Pantalla de bloqueo local:** al arrancar con passcode configurado, el contenido queda oculto hasta introducirlo. Passcode derivado con PBKDF2-HMAC-SHA256 (600.000 iteraciones, recomendación OWASP; los passcodes antiguos se migran solos tras la primera verificación correcta). Cambiar o eliminar la contraseña exige introducir la actual, y la nueva debe tener al menos 8 caracteres.
- **Protección contra fuerza bruta (Rate Limiting):** bloqueo temporal escalonado (3 s → 5 min) tras intentos fallidos consecutivos, **persistente entre reinicios** y aplicado igual en la pantalla de bloqueo y en los diálogos de verificación.
- **Descargas:** audios, imágenes y documentos se guardan con diálogo «Guardar como» en la carpeta Descargas, con aviso en bandeja al completar (sin nombre de fichero si la app está bloqueada).
- **Navegación confinada:** la vista principal solo carga dominios de WhatsApp; los enlaces externos se abren en el navegador del sistema. Los permisos web se conceden solo para micrófono, cámara y notificaciones de WhatsApp; el resto se deniega.
- **Bandeja del sistema (Tray Icon):** integración nativa con el área de notificación de Linux (`QSystemTrayIcon`), minimizado en segundo plano y menú contextual rápido.
- **Notificaciones de escritorio nativas:** mensajes entrantes integrados con el sistema de notificaciones, protegiendo la privacidad si la aplicación se encuentra bloqueada.
- **Bloqueo por inactividad:** configurable (1–60 min) y persistente entre sesiones. Solo actúa si hay contraseña configurada.
- **Bloqueo manual:** `Ctrl+L` o menú *Configuración → Bloquear ahora*.
- **Tema oscuro MyKOS:** aplicado sobre WhatsApp Web (variables CSS + reglas de refuerzo).
- **Watchdog de conexión:** banner offline y recarga con backoff exponencial solo si WhatsApp sigue desconectado.
- **Polyfills:** arrastrar y soltar múltiples archivos (fotos, vídeos y documentos) y recuperación anti-bucle de Service Workers corruptos.
- **Perfil persistente:** la sesión de WhatsApp sobrevive entre arranques.

## 🛠️ Requisitos

- Qt 6 (Core, Gui, Widgets, WebEngineWidgets, Network, opcionalmente Test)
- CMake 3.16+
- GCC o Clang con soporte C++17

## 🔨 Compilación y Tests

```bash
chmod +x build.sh
./build.sh
```

O manualmente:

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
ctest --output-on-failure
```

Si tu Qt 6 no está en las rutas del sistema, indícalo sin tocar el código:

```bash
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/ruta/a/Qt/6.x/gcc_64
# o bien:  QT_ROOT=/ruta/a/Qt/6.x/gcc_64 cmake .. -DCMAKE_BUILD_TYPE=Release
```

## ▶️ Ejecución

```bash
./build/MyKOS-Whats
```

## 📁 Estructura del Proyecto

```
mykos-whats/
├── .github/workflows/     # CI y release (instaladores Linux/Windows)
├── CMakeLists.txt
├── LICENSE
├── build.sh
├── README.md
├── data/
│   └── mykos-whats.desktop
├── packaging/
│   ├── linux/             # build-deb.sh
│   └── windows/           # instalador Inno Setup
├── resources/
│   └── icons/             # iconos en varios tamaños (.png y .ico)
├── src/
│   ├── main.cpp
│   ├── core/
│   │   ├── app_lock.h
│   │   └── app_lock.cpp
│   ├── ui/
│   │   ├── lockoverlay.h
│   │   ├── lockoverlay.cpp
│   │   ├── mainwindow.h
│   │   └── mainwindow.cpp
│   └── web/
│       └── scripts/
│           ├── activity-tracker.js
│           ├── connection-watchdog.js
│           ├── file-drop.js
│           ├── sw-recovery.js
│           └── theme-control.js
└── tests/
    └── test_app_lock.cpp
```

## 🔒 Modelo de Seguridad y Limitaciones

- **Protección a nivel de UI:** La pantalla de bloqueo local y el temporizador de inactividad ocultan la interfaz para evitar miradas indiscretas o acceso casual no autorizado en el entorno físico del usuario.
- **Protección contra fuerza bruta:** Emplea PBKDF2-HMAC-SHA256 (600.000 iteraciones, salt aleatorio de 16 bytes generado con el generador del sistema y comparación en tiempo constante) combinado con un bloqueo temporal (*rate limiting*) escalonado y persistente entre reinicios tras intentos fallidos consecutivos.
- **Superficie web mínima:** la vista solo navega a dominios de WhatsApp (lo demás va al navegador del sistema), los permisos web se limitan a micrófono/cámara/notificaciones y los plugins están desactivados.
- **Restablecimiento destructivo:** Si se restablece la contraseña desde la pantalla de bloqueo, se eliminan completamente las cookies, caché y datos del perfil de Chromium/QWebEngine, cerrando la sesión de WhatsApp para asegurar que un atacante físico no acceda a las conversaciones.
- **Limitación en disco:** La sesión web y las cookies de QWebEngine se guardan en el directorio de usuario (`~/.config` y `~/.local/share`) según el comportamiento estándar de Chromium. Esta protección está diseñada como barrera visual/local y no sustituye al cifrado completo de disco (LUKS) ni protege frente a accesos directos al sistema de archivos con permisos de usuario o superusuario.

## ⚖️ Aviso Legal (Disclaimer)

Este proyecto es un cliente de escritorio no oficial basado en la interfaz web oficial de WhatsApp Web. No está afiliado, asociado, autorizado, respaldado ni conectado de ninguna manera oficial con WhatsApp LLC, Meta Platforms, Inc. o cualquiera de sus subsidiarias o filiales. El nombre *WhatsApp*, así como los nombres, marcas, insignias e imágenes relacionados son marcas registradas de sus respectivos propietarios.

## ✅ Lista de comprobación manual

Tras compilar, conviene verificar a mano (la CI solo cubre `AppLock`):

1. Descargar un audio, una imagen y un documento: diálogo de guardado y aviso al terminar.
2. Pulsar un enlace externo en un chat: debe abrirse en el navegador del sistema, no dentro de la app.
3. Grabar un audio (micrófono) y pegar una imagen desde el portapapeles.
4. Cambiar la contraseña: debe pedir la actual y rechazar nuevas de menos de 8 caracteres.
5. Fallar la contraseña 3 veces, reiniciar la app: el bloqueo temporal debe seguir vigente.
6. Sin contraseña, esperar el tiempo de inactividad: no debe aparecer pantalla de bloqueo.

## 📜 Licencia

MIT — ver [LICENSE](LICENSE).
