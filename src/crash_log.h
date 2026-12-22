#pragma once

namespace CrashLog {
    // Inicializa captura de exceções fatais (SEH/terminate/sinais) e callback de log do raylib.
    // Em caso de crash, gera "crash.log" com código do erro, endereço e histórico recente.
    void Init();
    void Log(const char* category, const char* message);
    void Shutdown();
}
