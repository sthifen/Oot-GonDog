#!/bin/bash
# pc/appimage.sh APPIMAGETOOL RUNTIME SALIDA: mete build-app/lin/GonDog en un AppImage. Dentro de la imagen gondog-lin.
set -e; cd "$(dirname "$0")/.."; D=$(mktemp -d)/GonDog.AppDir; mkdir -p $D/usr/bin $D/usr/share/icons/hicolor/256x256/apps $D/usr/share/applications $D/usr/share/licenses/GonDog
install -m755 build-app/lin/GonDog $D/usr/bin/GonDog; cp pc/gondog.png $D/gondog.png; ln -s gondog.png $D/.DirIcon; cp pc/gondog.png $D/usr/share/icons/hicolor/256x256/apps/
cat > $D/gondog.desktop <<X
[Desktop Entry]
Type=Application
Name=GonDog
Comment=Prepara Zelda en la Switch desde la PC
Comment[en]=Set up Zelda on your Switch from your computer
Exec=GonDog
Icon=gondog
Categories=Utility;
StartupWMClass=GonDog
Terminal=false
X
cp $D/gondog.desktop $D/usr/share/applications/; cp pc/LICENCIAS.txt $D/usr/share/licenses/GonDog/; ln -s usr/bin/GonDog $D/AppRun
chmod +x "$1"; ARCH=x86_64 "$1" --appimage-extract-and-run --no-appstream --runtime-file "$2" $D "$3"; chmod 755 "$3"; ls -la "$3"
