================================================================================
  DJM-T1 DriverKit Driver - Instalador para macOS
  Versión: 2.0.0 | Apple Silicon (arm64) | macOS 27 o superior
================================================================================

DESCRIPCIÓN
-----------
Este paquete instala el controlador (driver) del mezclador Pioneer DJM-T1
para macOS utilizando la arquitectura moderna de DriverKit de Apple.

Reemplaza el antiguo KEXT (kernel extension) que solo funcionaba en Intel
y macOS antiguo.

COMPONENTES INSTALADOS
----------------------
1. DJMT1AudioDriverExtension   -> /Library/DriverExtensions/
   (Controlador del dispositivo USB DJM-T1)

2. DJMT1AudioClientLib         -> /Library/Frameworks/
   (Biblioteca de API para aplicaciones)

3. DJM-T1 Setup.app            -> /Applications/Pioneer/
   (Aplicación de configuración del mezclador)

REQUISITOS DEL SISTEMA
----------------------
- Mac con Apple Silicon (M1, M2, M3, M4 o superior)
- macOS 27 o posterior
- Conexión USB al Pioneer DJM-T1

INSTRUCCIONES DE INSTALACIÓN
----------------------------
1. Descarga y abre el archivo "DJM-T1 Driver Installer.dmg"
2. Arrastra la carpeta "DJM-T1 Driver Installer" a tu escritorio
3. Abre Terminal (Aplicaciones > Utilidades > Terminal)
4. Navega a la carpeta:
      cd ~/Desktop/"DJM-T1 Driver Installer"
5. Ejecuta el instalador con privilegios de administrador:
      sudo ./install-djm-t1-driverkit.sh
6. Ingresa tu contraseña cuando se te solicite

ACTIVACIÓN DEL DRIVER (OBLIGATORIO)
-----------------------------------
Después de instalar, debes activar la extensión del sistema:

1. Abre "Ajustes del Sistema" (System Settings)
2. Ve a "Privacidad y Seguridad" (Privacy & Security)
3. Desplázate hacia abajo hasta "Extensiones del Sistema"
4. Busca "DJMT1AudioDriverExtension" y activa el interruptor
5. Si el sistema lo solicita, reinicia tu Mac

USO
---
Después de activar y reiniciar (si es necesario):

1. Abre la aplicación "DJM-T1 Setup" desde:
   /Applications/Pioneer/DJM-T1 Setup.app
2. Conecta tu Pioneer DJM-T1 por USB
3. Configura los canales de entrada, nivel de boost y canal MIDI
4. El dispositivo estará disponible en Core Audio para tus apps de DJ

DESINSTALACIÓN
--------------
Para desinstalar el driver completamente:

1. Cierra la app "DJM-T1 Setup"
2. En Terminal, ejecuta:
      sudo rm -rf /Library/DriverExtensions/DJMT1AudioDriverExtension
      sudo rm -rf /Library/Frameworks/DJMT1AudioClientLib
      sudo rm -rf "/Applications/Pioneer/DJM-T1 Setup.app"
3. En Ajustes del Sistema > Privacidad y Seguridad > Extensiones del Sistema,
   desactiva "DJMT1AudioDriverExtension"
4. Reinicia tu Mac

SOPORTE Y SOLUCIÓN DE PROBLEMAS
-------------------------------
- Si el driver no carga: Verifica que esté code-signado con Apple Developer ID
  y notarizado por Apple. Sin esto, macOS bloqueará la extensión.
- Si el dispositivo no se detecta: Desconecta y vuelve a conectar el DJM-T1
  por USB. Asegúrate de que esté encendido.
- Si la app no abre: Verifica que esté en /Applications/Pioneer/ y que tengas
  permisos para ejecutarla.

NOTA LEGAL
----------
Pioneer DJ Corporation. Copyright 2026.
Este software se proporciona "tal cual" sin garantías de ningún tipo.

================================================================================
