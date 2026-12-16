#!/usr/bin/env python3
"""
tools/package_windows.py
Empacota a versão PC (Windows x64) em `heroes_lore_2_windows_x64.zip`.

O build padrão do MSYS2 UCRT64 usa o SDL2_mixer do sistema, que importa no
load-time ~20 DLLs de codecs (FluidSynth, PortAudio, Readline, FLAC, MP3,
Vorbis, Opus, XMP, GME, WavPack, etc.) mesmo o jogo usando apenas WAV e MIDI.
Para enxugar o pacote, este script compila o SDL2_mixer de `third_party/SDL2_mixer`
com decodificadores embutidos (dr_flac, minimp3, stb_vorbis e Timidity) e
`SDL2MIXER_VENDORED=ON`, gerando uma DLL que depende somente de SDL2.dll.

Conjunto final de DLLs (7 no total):
  SDL2.dll, SDL2_mixer.dll (mínimo), SDL3.dll (carregada pelo sdl2-compat),
  libiconv-2.dll (dependência do SDL3), libgcc_s_seh-1.dll,
  libstdc++-6.dll, libwinpthread-1.dll.

O ZIP é gerado com layout plano (heroes_lore_2.exe, DLLs e assets/ na raiz),
compatível com o auto-updater OTA e com o CI.
"""

import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD_DIR = ROOT / "build"
DIST_DIR = ROOT / "dist_windows"
ZIP_PATH = ROOT / "heroes_lore_2_windows_x64.zip"
MIXER_SRC = ROOT / "third_party" / "SDL2_mixer"
MIXER_BUILD = BUILD_DIR / "sdl2_mixer_min"

# DLLs de runtime necessárias quando o SDL2_mixer mínimo é usado.
# (SDL2.dll é sdl2-compat e carrega SDL3.dll dinamicamente; SDL3 importa libiconv-2.)
RUNTIME_DLLS = [
    "SDL2.dll",
    "SDL3.dll",
    "libiconv-2.dll",
    "libgcc_s_seh-1.dll",
    "libstdc++-6.dll",
    "libwinpthread-1.dll",
]

# Pastas/arquivos de assets que não devem ir para o pacote:
#  - assets/rms: saves, armazém e ouro locais do desenvolvedor
#  - ícones-fonte PNG (o ícone da janela vem de ui/app_icon.rgba e o .ico está embutido no .exe)
ASSETS_IGNORAR = {"rms"}
ASSETS_ARQUIVOS_IGNORAR = {"heroes_lore_2_icon_1024.png", "icon.png"}


def encontrar_prefixo_msys():
    """Localiza um prefixo MSYS2 UCRT64 com gcc, cmake, ninja e SDL2."""
    candidatos = [
        os.environ.get("MINGW_PREFIX", ""),
        os.environ.get("MSYSTEM_PREFIX", ""),
        r"C:\msys64\ucrt64",
        r"D:\msys64\ucrt64",
        r"C:\msys64\mingw64",
        r"D:\msys64\mingw64",
    ]
    for c in candidatos:
        if not c:
            continue
        p = Path(c)
        if all((p / "bin" / exe).exists() for exe in ("gcc.exe", "cmake.exe", "ninja.exe")):
            return p
    return None


def compilar_sdl2_mixer_minimo():
    """Compila o SDL2_mixer mínimo (decodificadores embutidos) e retorna o caminho da DLL."""
    if not (MIXER_SRC / "CMakeLists.txt").exists():
        return None

    prefixo = encontrar_prefixo_msys()
    if prefixo is None:
        print("[Pacote] AVISO: toolchain MSYS2 UCRT64 não encontrada; usando SDL2_mixer do sistema.")
        return None

    env = os.environ.copy()
    env["PATH"] = str(prefixo / "bin") + os.pathsep + env.get("PATH", "")
    cmake = str(prefixo / "bin" / "cmake.exe")
    gcc = str(prefixo / "bin" / "gcc.exe")

    if not (MIXER_BUILD / "CMakeCache.txt").exists():
        print("[Pacote] Configurando SDL2_mixer mínimo (decodificadores embutidos)...")
        cmd = [
            cmake, "-S", str(MIXER_SRC), "-B", str(MIXER_BUILD), "-G", "Ninja",
            "-DCMAKE_BUILD_TYPE=Release",
            "-DBUILD_SHARED_LIBS=ON",
            f"-DCMAKE_PREFIX_PATH={prefixo.as_posix()}",
            f"-DCMAKE_C_COMPILER={gcc}",
            "-DSDL2MIXER_VENDORED=ON",
            "-DSDL2MIXER_OPUS=OFF",
            "-DSDL2MIXER_MOD=OFF",
            "-DSDL2MIXER_WAVPACK=OFF",
            "-DSDL2MIXER_GME=OFF",
            "-DSDL2MIXER_CMD=OFF",
            "-DSDL2MIXER_SAMPLES=OFF",
        ]
        subprocess.run(cmd, check=True, env=env)

    print("[Pacote] Compilando SDL2_mixer mínimo...")
    subprocess.run([cmake, "--build", str(MIXER_BUILD)], check=True, env=env)

    dll = MIXER_BUILD / "SDL2_mixer.dll"
    if not dll.exists():
        return None
    return dll


def copiar_assets_limpos(origem: Path, destino: Path):
    """Copia build/assets excluindo saves (rms) e ícones-fonte não usados em runtime."""
    total = 0
    for dirpath, dirnames, filenames in os.walk(origem):
        rel = Path(dirpath).relative_to(origem)
        if rel == Path("."):
            dirnames[:] = [d for d in dirnames if d not in ASSETS_IGNORAR]
            filenames = [f for f in filenames if f not in ASSETS_ARQUIVOS_IGNORAR]
        dirnames.sort()
        filenames.sort()
        alvo_dir = destino / rel
        alvo_dir.mkdir(parents=True, exist_ok=True)
        for f in filenames:
            shutil.copy2(Path(dirpath) / f, alvo_dir / f)
            total += 1
    return total


def main():
    exe = BUILD_DIR / "heroes_lore_2.exe"
    assets = BUILD_DIR / "assets"
    if not exe.exists():
        print(f"[ERRO] Executável não encontrado: {exe} (compile com 'cmake --build build').")
        sys.exit(1)
    if not assets.is_dir():
        print(f"[ERRO] Pasta de assets não encontrada: {assets}")
        sys.exit(1)

    mixer_min = compilar_sdl2_mixer_minimo()

    if DIST_DIR.exists():
        shutil.rmtree(DIST_DIR)
    DIST_DIR.mkdir(parents=True)

    print("[Pacote] Copiando executável e DLLs...")
    shutil.copy2(exe, DIST_DIR / exe.name)

    dlls_copiadas = []
    if mixer_min is not None:
        shutil.copy2(mixer_min, DIST_DIR / "SDL2_mixer.dll")
        dlls_copiadas.append("SDL2_mixer.dll")
        for nome in RUNTIME_DLLS:
            origem = BUILD_DIR / nome
            if not origem.exists():
                print(f"[ERRO] DLL de runtime ausente em build/: {nome}")
                sys.exit(1)
            shutil.copy2(origem, DIST_DIR / nome)
            dlls_copiadas.append(nome)
    else:
        # Fallback: SDL2_mixer do sistema exige todas as DLLs copiadas pelo CMake.
        for origem in sorted(BUILD_DIR.glob("*.dll")):
            shutil.copy2(origem, DIST_DIR / origem.name)
            dlls_copiadas.append(origem.name)

    n_assets = copiar_assets_limpos(assets, DIST_DIR / "assets")
    print(f"[Pacote] {n_assets} arquivos de assets copiados (sem assets/rms).")

    if ZIP_PATH.exists():
        ZIP_PATH.unlink()

    print(f"[Pacote] Gerando {ZIP_PATH.name}...")
    n_arquivos = 0
    with zipfile.ZipFile(ZIP_PATH, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for caminho in sorted(DIST_DIR.rglob("*")):
            if caminho.is_file():
                zf.write(caminho, caminho.relative_to(DIST_DIR).as_posix())
                n_arquivos += 1

    tam_mb = ZIP_PATH.stat().st_size / (1024 * 1024)
    print(f"[Pacote] Concluído: {ZIP_PATH.name} ({tam_mb:.2f} MB, {n_arquivos} arquivos, {len(dlls_copiadas)} DLLs)")
    print("[Pacote] DLLs incluídas: " + ", ".join(sorted(dlls_copiadas)))


if __name__ == "__main__":
    main()
