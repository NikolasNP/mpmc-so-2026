\# MPMC — Múltiplos Produtores / Múltiplos Consumidores



Trabalho Prático 02/2026 — Sistemas Operacionais (UnB/CIC) — Prof. Alba Melo



\## Descrição

Sistema com múltiplos produtores e consumidores implementado em C sobre

IPC Unix, em dois paradigmas:

1\. Memória compartilhada + semáforos (shm/sem), segmentos de 2048 bytes

2\. Troca de mensagens (filas msg)



\## Estrutura

\- `src/mpmc.c`        — processo principal e laço de comandos (`>>`)

\- `src/shell.c`       — leitura e validação de comandos

\- `src/shm\_mod.c`     — módulo de memória compartilhada + semáforos

\- `src/msg\_mod.c`     — módulo de filas de mensagens

\- `src/produtor.c`    — lógica do processo `produz`

\- `src/consumidor.c`  — lógica do processo `consome`

\- `include/common.h`  — constantes e estruturas compartilhadas

\- `docs/`, `tests/`   — documentação e roteiros de teste



\## Compilação

&#x20;   make

&#x20;   make clean



\## Uso

&#x20;   ./mpmc p paradigma \&

&#x20;   >> produz p n\_msgs ack \&

&#x20;   >> consome p n\_msgs ack \&

&#x20;   >> shutdown



\- `p`: número de produtores (= número de buffers)

\- `paradigma`: 1 = memória compartilhada, 2 = troca de mensagens

\- `ack`: 1 = espera confirmação/bloqueia, 2 = não espera



\## Equipe

| Integrante | Responsabilidade |

|---|---|

| 1 | Processo principal, shell e integração |

| 2 | (preencher) |

| 3 | (preencher) |

| 4 | (preencher) |



\## Status

\- \[ ] Interfaces definidas

\- \[ ] Módulo shm

\- \[ ] Módulo msg

\- \[ ] Produtor / Consumidor

\- \[ ] Processo principal

\- \[ ] Integração e testes

\- \[ ] Shutdown e limpeza de IPC



\## Limpeza de IPC (se o programa travar)

&#x20;   ipcs

&#x20;   ipcrm -a
