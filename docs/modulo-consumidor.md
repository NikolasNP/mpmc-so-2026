# Módulo consumidor e contabilidade de consumo (Integrante 5 — Ana)

## Arquivos
- `include/consumidor.h`, `src/consumidor.c` — comando `consome p n_msgs ack`
- `include/consumo.h`, `src/consumo.c` — total consumido por estrutura e confirmação (ack) para o produtor
- `tests/test_consumidor.c`, `tests/test_mpmc_consumidor.sh`, `tests/consumidor.mk` — testes

## Comportamento do `consome`
| ack | Mensagens suficientes | Faltam mensagens |
|---|---|---|
| 1 | consome n_msgs e termina | fica bloqueado até chegarem |
| 2 | consome n_msgs e termina | imprime `erro: ... consumidas k de n` e termina |

Cada mensagem consumida:
1. soma 1 ao contador da estrutura (lido pelo mpmc no `shutdown`);
2. envia uma confirmação ao produtor (PID que está na mensagem).

## Interface

```c
/* consumidor.h */
int consumidor_executar(int paradigma, int idx, int n_msgs, int ack);

/* consumo.h — usado pelo mpmc */
int  consumo_init(int P);       /* no pai, antes de qualquer fork */
long consumo_total(int idx);    /* no shutdown, para 1..P */
int  consumo_destroy(void);     /* no shutdown */

/* consumo.h — usado pelo produtor */
int consumo_estruturas(void);               /* P, para o modo striped */
int consumo_preparar_confirmacao(void);     /* antes do primeiro envio */
int consumo_aguardar_confirmacoes(int n);   /* ack=1: espera n consumos */
```

## Como funciona
- **Contadores:** segmento shm com `long[P+1]`, protegido por um semáforo
  (mutex) com `SEM_UNDO`. Assim, um consumidor morto no `shutdown` dentro
  da seção crítica não trava os demais.
- **Confirmação (ack=1):** o consumidor envia `SIGRTMIN` com `sigqueue` ao
  PID do produtor. Sinais de tempo real entram em fila, então nenhuma
  confirmação se perde. O produtor conta as confirmações com `sigwaitinfo`.
  O `consumo_init` bloqueia esse sinal no mpmc, e todos os filhos herdam a
  máscara, então nenhum processo morre por uma confirmação inesperada.

## Para a Malu (paradigma 1)
O consumidor e o produtor já chamam estas funções (declaradas como `weak`
enquanto `shm_mod.c` não existe):

```c
int shm_send(int estrutura, const mensagem_t *m, int bloqueante);
int shm_receive(int estrutura, mensagem_t *m, int bloqueante);
/* bloqueante = 0 e buffer vazio/cheio: retorna -1 com errno = EAGAIN */
```
Se a interface for outra, basta ajustar `receber()` em `consumidor.c` e
`envia_mensagem()` em `produtor.c`.

## Testes
    make test-consumidor

Cobrem: ack=2 com falta de mensagens, ack=1 bloqueando, produtor esperando
confirmação, 4 consumidores concorrentes (1000 mensagens) sem condição de
corrida, erros de parâmetro, remoção dos recursos e os exemplos 3.2 e 3.3
do enunciado, além da verificação de que não sobra recurso IPC.
