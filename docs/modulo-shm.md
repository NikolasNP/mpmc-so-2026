# Módulo de memória compartilhada (Integrante 2 — Malu)

Paradigma 1: cada estrutura 1..P é um segmento shm de **2048 bytes** com
um buffer circular de mensagens, sincronizado por semáforos System V.

## Arquivos
- `include/shm_mod.h`, `src/shm_mod.c`
- `tests/test_shm.c`, `tests/test_shm.mk` (`make test-shm`)

## Layout do segmento
```
| cabeca | cauda | consumidas | slot[0] | slot[1] | ... |   (2048 bytes)
```
Cada `mensagem_t` ocupa 24 bytes, então cabem 84 mensagens por estrutura.
Quando o buffer enche, o produtor bloqueia até um consumidor liberar vaga.

## Semáforos (um conjunto por estrutura)
| Semáforo | Valor inicial | Função |
|---|---|---|
| `SEM_MUTEX` | 1 | exclusão mútua no buffer (`SEM_UNDO`) |
| `SEM_VAGAS` | capacidade | posições livres: o produtor faz P, o consumidor faz V |
| `SEM_ITENS` | 0 | mensagens disponíveis: o consumidor faz P, o produtor faz V |
| `SEM_TURNO` | 1 | vez do consumidor (opcional; o projeto usa a do módulo `consumo`) |

É o esquema clássico de produtor/consumidor com buffer limitado: os
semáforos de vagas e itens fazem o bloqueio, e o mutex evita condição
de corrida em `cabeca`/`cauda`.

## Interface
```c
int  shm_init(int P);                                  /* no pai, antes do fork */
int  shm_send(int idx, const mensagem_t *m, shm_modo_t modo);
int  shm_receive(int idx, mensagem_t *m, shm_modo_t modo);
int  shm_destroy(void);                                /* no shutdown */
int  shm_get_total(void);
long shm_total_consumido(int idx);
```
`modo`: `SHM_BLOQUEANTE` ou `SHM_NAO_BLOQUEANTE`. Sem bloqueio, buffer cheio
retorna `EAGAIN` e buffer vazio retorna `ENOMSG`. Mesmos códigos de erro do
módulo de filas (`ENODEV`, `ENOENT`, `EINVAL`).
