#!/usr/bin/env bash
# Compila el eco de ejemplo de Steinberg, que tiene licencia MIT, y lo deja en la
# carpeta de plugins VST3 indicada. Las escenas de test/servicio lo usan.
set -euo pipefail

destino=$1
revision=9fad9770f2ae8542ab1a548a68c1ad1ac690abe0 # v3.8.0_build_66
temporal=$(mktemp -d)

git init -q "$temporal/sdk"
cd "$temporal/sdk"
git remote add origin https://github.com/steinbergmedia/vst3sdk.git
git fetch -q --depth 1 origin "$revision"
git checkout -q FETCH_HEAD
git submodule --quiet update --init --depth 1 base cmake pluginterfaces public.sdk

cmake -S . -B compilado -DCMAKE_BUILD_TYPE=Release \
	-DSMTG_ENABLE_VSTGUI_SUPPORT=OFF -DSMTG_ENABLE_VST3_HOSTING_EXAMPLES=OFF \
	-DSMTG_RUN_VST_VALIDATOR=OFF -DSMTG_CREATE_MODULE_INFO=OFF -DSMTG_CREATE_PLUGIN_LINK=OFF \
	-DSMTG_ENABLE_AUV2_BUILDS=OFF > compilado.txt
cmake --build compilado --config Release --target adelay --parallel >> compilado.txt || { cat compilado.txt; exit 1; }

plugin=$(find compilado -type d -name adelay.vst3 -path '*Release*' | head -1)
[ -n "$plugin" ] || { echo "No se compiló adelay.vst3"; exit 1; }
mkdir -p "$destino"
cp -R "$plugin" "$destino/"
echo "Plugin de prueba en $destino/adelay.vst3"
