@echo off
setlocal

echo === [1/4] Atualizando repositorio (git pull) ===
git pull
if errorlevel 1 (
    echo Erro ao executar git pull.
    pause
    exit /b 1
)

if not exist build\CMakeCache.txt (
    echo === [2/4] Configurando CMake ===
    cmake -B build -S .
    if errorlevel 1 (
        echo Erro ao configurar CMake.
        pause
        exit /b 1
    )
) else (
    echo === [2/4] CMake ja configurado (pulando) ===
)

echo === [3/4] Compilando Release ===
cmake --build build --config Release
if errorlevel 1 (
    echo Erro na compilacao.
    pause
    exit /b 1
)

echo === [4/4] Executando ArcaneHeist ===
.\build\Release\ArcaneHeist.exe
