#!/bin/bash
#===============================================================================
# DJM-T1 DriverKit Driver Installer for macOS
# Instala el DriverExtension, ClientLib y Setup App
# Requiere: sudo, Apple Silicon (arm64), macOS 27 o superior
#===============================================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

echo "=============================================="
echo "  DJM-T1 DriverKit Driver Installer"
echo "  Target: macOS 27+ | Apple Silicon"
echo "=============================================="
echo ""

# Verificar arquitectura Apple Silicon
ARCH=$(uname -m)
if [ "$ARCH" != "arm64" ]; then
    echo "ERROR: Este driver requiere Apple Silicon (arm64). Tu Mac es: $ARCH"
    echo "       No se puede instalar en Intel."
    exit 1
fi

# Verificar versión de macOS (27+)
MACOS_VERSION=$(sw_vers -productVersion | cut -d. -f1)
if [ "$MACOS_VERSION" -lt 27 ]; then
    echo "ERROR: Se requiere macOS 27 o superior. Tienes: $MACOS_VERSION"
    exit 1
fi

echo "[OK] Arquitectura: $ARCH"
echo "[OK] macOS: $(sw_vers -productVersion)"
echo ""

# Rutas de destino
DEST_EXT_SYSTEM="/Library/DriverExtensions"
DEST_EXT_USER="$HOME/Library/DriverExtensions"
DEST_FRAMEWORK="/Library/Frameworks"
DEST_APP="/Applications/Pioneer"
DRIVER_NAME="DJMT1AudioDriverExtension"
CLIENT_LIB="DJMT1AudioClientLib"
APP_NAME="DJM-T1 Setup"

# Verificar que los binarios existen
if [ ! -f "$BUILD_DIR/$DRIVER_NAME" ]; then
    echo "ERROR: No se encontró $DRIVER_NAME en $BUILD_DIR"
    echo "       Primero compila el driver con ./build.sh"
    exit 1
fi

if [ ! -f "$BUILD_DIR/$CLIENT_LIB" ]; then
    echo "ERROR: No se encontró $CLIENT_LIB en $BUILD_DIR"
    exit 1
fi

echo "[1/4] Copiando DriverExtension ..."
# Intentar ubicación del sistema primero
if sudo mkdir -p "$DEST_EXT_SYSTEM" 2>/dev/null && sudo cp "$BUILD_DIR/$DRIVER_NAME" "$DEST_EXT_SYSTEM/" 2>/dev/null; then
    sudo chown -R root:wheel "$DEST_EXT_SYSTEM/$DRIVER_NAME" 2>/dev/null
    sudo chmod 755 "$DEST_EXT_SYSTEM/$DRIVER_NAME" 2>/dev/null
    echo "      OK (ubicacion del sistema)"
    DRIVER_INSTALLED_SYSTEM=1
else
    echo "      AVISO: No se pudo escribir en /Library/DriverExtensions (SIP bloqueado)"
    # Intentar ubicacion de usuario
    mkdir -p "$DEST_EXT_USER"
    cp "$BUILD_DIR/$DRIVER_NAME" "$DEST_EXT_USER/"
    chmod 755 "$DEST_EXT_USER/$DRIVER_NAME"
    echo "      OK (ubicacion de usuario: $DEST_EXT_USER)"
    echo "      NOTA: Mueve el archivo a /Library/DriverExtensions despues de deshabilitar SIP"
    DRIVER_INSTALLED_SYSTEM=0
fi

echo ""
echo "[2/4] Copiando ClientLib ..."
if sudo mkdir -p "$DEST_FRAMEWORK" 2>/dev/null && sudo cp "$BUILD_DIR/$CLIENT_LIB" "$DEST_FRAMEWORK/" 2>/dev/null; then
    sudo chown -R root:wheel "$DEST_FRAMEWORK/$CLIENT_LIB" 2>/dev/null
    sudo chmod 755 "$DEST_FRAMEWORK/$CLIENT_LIB" 2>/dev/null
    echo "      OK (ubicacion del sistema)"
else
    echo "      AVISO: No se pudo escribir en /Library/Frameworks (SIP bloqueado)"
    mkdir -p "$HOME/Library/Frameworks"
    cp "$BUILD_DIR/$CLIENT_LIB" "$HOME/Library/Frameworks/"
    chmod 755 "$HOME/Library/Frameworks/$CLIENT_LIB"
    echo "      OK (ubicacion de usuario: $HOME/Library/Frameworks)"
fi

echo ""
echo "[3/4] Copiando Setup App ..."
if [ -d "$BUILD_DIR/$APP_NAME.app" ]; then
    if sudo mkdir -p "$DEST_APP" 2>/dev/null && sudo cp -R "$BUILD_DIR/$APP_NAME.app" "$DEST_APP/" 2>/dev/null; then
        sudo chown -R root:wheel "$DEST_APP/$APP_NAME.app" 2>/dev/null
        sudo chmod 755 "$DEST_APP/$APP_NAME.app" 2>/dev/null
        echo "      OK (ubicacion del sistema)"
    else
        echo "      AVISO: No se pudo escribir en /Applications (SIP bloqueado)"
        cp -R "$BUILD_DIR/$APP_NAME.app" "$HOME/Applications/" 2>/dev/null || \
            cp -R "$BUILD_DIR/$APP_NAME.app" "$HOME/Desktop/" 2>/dev/null || true
        echo "      Copiado a ubicacion de usuario"
    fi
else
    echo "      SKIP - DJM-T1 Setup.app no fue compilado"
fi

echo ""
echo "[4/4] Finalizando..."
echo ""
echo "=============================================="
echo "  INSTALACIÓN COMPLETADA"
echo "=============================================="
echo ""
echo "PASOS OBLIGATORIOS PARA ACTIVAR EL DRIVER:"
echo ""
echo "1. Si el driver se instalo en ubicacion de usuario, muevelo al sistema:"
echo "   sudo cp ~/Library/DriverExtensions/DJMT1AudioDriverExtension /Library/DriverExtensions/"
echo "   (Requiere deshabilitar SIP temporalmente)"
echo ""
echo "2. Abre 'Ajustes del Sistema' -> 'Privacidad y Seguridad'"
echo "3. Ve a 'Extensiones del Sistema'"
echo "4. Busca 'DJMT1AudioDriverExtension' y ACTIVALO"
echo "5. Reinicia tu Mac si se solicita"
echo ""
echo "6. Abre 'DJM-T1 Setup' desde /Applications/Pioneer/"
echo ""
echo "=============================================="
echo "  REQUISITO CRITICO PARA DISTRIBUCION"
echo "=============================================="
echo ""
echo "Para que este driver funcione en macOS de cualquier usuario:"
echo ""
echo "1. Code signing con Apple Developer ID (requiere cuenta $99/año):"
echo "   codesign --entitlements Entitlements.plist --sign \\"
echo "     \"Developer ID Application\" DJMT1AudioDriverExtension"
echo ""
echo "2. Notarizacion de Apple (obligatorio):"
echo "   xcrun notarytool submit DJMT1AudioDriverExtension \\"
echo "     --apple-id tu@email.com --team-id TU_EQUIPO --wait"
echo ""
echo "3. Sin code signing y notarizacion, macOS bloqueara el"
echo "   DriverExtension con error 'bloqueado por seguridad'."
echo ""
echo "=============================================="
