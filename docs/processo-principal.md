# Processo principal e shell (Integrante 1 — Nikolas)

## Arquivos
- `src/mpmc.c` — inicialização, laço de comandos, criação dos filhos, shutdown
- `include/shell.h`, `src/shell.c` — leitura e validação dos comandos

## Inicialização (`./mpmc p paradigma`)
1. Valida os argumentos (`p >= 1`, paradigma 1 ou 2).
2. Cria as P estruturas: `shm_init(P)` (paradigma 1) ou `msg_init(P)`
   (paradigma 2).
3. `consumo_init(P)`: contadores, vez do consumidor e bloqueio do sinal de
   confirmação. Tudo é feito **antes de qualquer fork**, para os filhos
   herdarem os recursos.

## Shell (`>>`)
`shell_ler()` lê uma linha e valida:
- `produz p n_msgs ack`: `0 <= p <= P` (0 = striped)
- `consome p n_msgs ack`: `1 <= p <= P`
- `n_msgs` de 1 a 1024 e `ack` 1 ou 2
- `shutdown`

Índice inválido gera, por exemplo, `erro: fila 3 nao existe`. O `&` no fim
é aceito e ignorado.

## Filhos
Cada `produz`/`consome` vira um `fork()`. O mpmc registra PID, tipo,
estrutura e hora de início numa tabela e volta na hora para o `>>`.
- `SIGCHLD` recolhe os filhos que terminam (sem zumbis) e anota a hora do fim.
- O filho ignora `SIGINT`: o Ctrl+C é tratado só pelo mpmc, que faz o shutdown.

## Shutdown
1. Envia `SIGTERM` aos filhos ainda ativos e espera cada um.
2. Imprime o tempo de execução de cada processo.
3. Imprime o total de mensagens consumidas em cada estrutura (`consumo_total`).
4. Remove os recursos IPC: `consumo_destroy`, `msg_destroy`/`shm_destroy`.
5. Imprime o tempo de operação do mpmc.

Se o mpmc for morto com `kill -9`, os recursos ficam no sistema. Veja
"Limpeza de IPC" no README.
