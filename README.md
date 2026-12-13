# ViceMP Launcher — GTA 6 Edition (`VI:MP v3.3`)

Aplicativo Win32 em C++17 com visual inspirado no GTA VI / SA-MP para gerenciar a lista de servidores multiplayer do **VI:MP**, testar conectividade UDP e configurar o arquivo `vimp.ini` por runner. Renderizado com superfícies DIB 32-bit opacas (`alpha = 0xFF` e `ACCENT_DISABLED`) para evitar transparência indesejada do DWM / Windhawk.

## Recursos

- **Lista de Servidores & Teste Online (`Atualizar Lista` / `Testar Servidor Online`)**:
  - Consulta servidores UDP (protocolo VI:MP v2 INFO + fallback legado) exibindo nome, jogadores, ping e status (`ONLINE` / `OFFLINE`).
  - Permite cadastrar (`+ Adicionar`), remover e testar individualmente qualquer servidor sem monitoramento automático em segundo plano.
- **Editor Completo do `vimp.ini`**:
  - Configura `server` (IP/Host e Porta), `name` (apelido), `move` (`lead`, `task`, `set`, `blend`), `delay_ms`, `ui_scale`, `tags`, `players_list` (`F3`), `notices`, `debug` (`F11`), `freeroam`, `tag_range` e `model`.
  - Botão **Aplicar no vimp.ini** grava direto na pasta `mods` do runner ativo preservando chaves extras existentes.
- **Seletor de Runner & Pasta `mods` Separada**:
  - Alterna entre **`Darner`**, **`Larp-AMD`**, **`Larp Community`** e **`Vodka`**, salvando separadamente a pasta `mods` de cada runner em `ViceMPLauncher.ini`.
  - Exibe status de `vimp.asi`, `ViceHook.dll` e `vimp.ini` e inclui atalho **Abrir Pasta Mods**.

## Uso Rápido

1. Execute [`dist/ViceMPLauncher.exe`](dist/ViceMPLauncher.exe) (ou a cópia na pasta do jogo).
2. Selecione seu runner (`Darner`, `Larp-AMD`, `Larp Community` ou `Vodka`) e confira a pasta `mods`.
3. Escolha um servidor na lista (ou use **Testar Servidor Online** / **Atualizar Lista**).
4. Ajuste seu apelido e opções do `vimp.ini` e clique em **Aplicar no vimp.ini**.

## Compilação

Requer **Zig C++** configurado em [`build.bat`](build.bat):

```bat
build.bat
```

O script compila os recursos em `src\launcher.rc` (`vicemp.ico` + `squad_art.bmp`), gera [`dist/ViceMPLauncher.exe`](dist/ViceMPLauncher.exe) e copia automaticamente para `D:\Jogos Portados\GTA 6\ViceMPLauncher.exe` quando a pasta existir.

## Estrutura do Projeto

- `src/launcher.cpp` — Interface Win32, consulta UDP, persistência `vimp.ini` / `ViceMPLauncher.ini` e `--selftest`.
- `src/launcher.rc` — Recursos embutidos (ícone `vicemp.ico` e arte `squad_art.bmp`).
- `src/protocol.h` — Estruturas de pacote UDP de consulta/resposta.
- `dist/ViceMPLauncher.exe` — Executável x64 compilado.
- `tests/check_pe.py` — Verificação de arquitetura e imports PE x64.
- `build.bat` — Script de compilação usando Zig C++.
