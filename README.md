# Byte Bound

Jogo de ação/puzzle top-down feito em C com raylib, para a matéria de Algoritmos e Estrutura de Dados I.

## Como compilar (Windows + MSYS2)

1. Instale o MSYS2 e a raylib (`pacman -S mingw-w64-ucrt-x86_64-raylib mingw-w64-ucrt-x86_64-gcc`).
2. Abra o terminal **MSYS2 UCRT64** e entre na pasta `src` do projeto:
   `cd "caminho/do/projeto/src"`
3. Compile **todos** os `.c`:
   ```
   mkdir -p output
   gcc *.c -o output/main.exe $(pkg-config --cflags --libs raylib)
   ```
4. Execute: `./output/main.exe` (o jogo acha sozinho a pasta `levels/` e `assets/`).

## Controles

| Tecla | Ação |
|---|---|
| WASD | mover |
| ESPAÇO | pegar / soltar bloco |
| P | pausar |
| R | reiniciar a fase (pausa / game over) |
| M | voltar ao menu |
| ENTER | confirmar / próxima fase |

## Fases

Cada fase é um arquivo `src/levels/levelN.txt` (numeração sequencial; o menu lista todas).

```
@name Nome da fase
@time 90                      tempo em segundos (padrão 60)
@slotbonus 5                  segundos extras ao preencher um slot pela 1ª vez (padrão 0)
@dark <0|1>                   visão limitada conforme o tempo acaba (padrão 1)
@bus <per> <ativo> <aviso>    ciclo do barramento em s (padrão 4 1.2 0.8; ativo + aviso < per)
@door <K-Z> <A-J>             porta K..Z abre ao preencher o slot A..J (fica aberta na tentativa)
@enemy <0-9> <K|S|R> <vel>    K = mata, S = atordoa, R = inverte controles
```

Depois, 18 linhas de 32 caracteres:

| Char | Significado |
|---|---|
| `#` | parede |
| `.` | chão |
| `=` | trilha de barramento (pulsa entre neutro, aviso e choque ativo) |
| `P` | início do jogador |
| `0-9` | extremos da patrulha de um inimigo (cada dígito aparece 2 vezes, em linha reta) |
| `a-j` | bloco de memória (a = valor 1, ...) |
| `A-J` | slot de memória (A aceita o bloco `a`, ...) |
| `K-Z` | porta vinculada a um slot via `@door` |

Obs.: a fonte padrão da raylib não tem acentos; use texto sem acento nos nomes de fase.
