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

Só um consumidor por vez retira mensagens de cada estrutura, e os pedidos
são atendidos em ordem de chegada (como no exemplo 3.2). Assim dois
consumidores nunca dividem as mensagens e ficam os dois travados (por
exemplo, 3 mensagens e dois pedidos de 2). Com `ack=2`, se outro
consumidor estiver com a vez, o consumidor não espera: imprime
`erro: estrutura i ocupada por outro consumidor; consumidas 0 de n`.

A saída mostra só um resumo por consumidor (`terminou: n mensagem(ns)...`),
para não esconder o prompt `>>` quando são muitas mensagens.

Cada mensagem consumida:
1. soma 1 ao contador da estrutura (lido pelo mpmc no `shutdown`);
2. envia uma confirmação ao produtor (PID que está na mensagem).

## Interface

```c
/* consumidor.h */
int consumidor_executar(int paradigma, int idx, int n_msgs, int ack);

/* consumo.h — usado pelo mpmc */
int  consumo_init(int P);       /* no pai, antes de qualquer fork */
long consumo_total(int idx);    /* no shutdown, para 1..P (os dois paradigmas) */
int  consumo_destroy(void);     /* no shutdown */

/* consumo.h — usado pelo produtor */
int consumo_estruturas(void);               /* P, para o modo striped */
int consumo_preparar_confirmacao(void);     /* antes do primeiro envio */
int consumo_aguardar_confirmacoes(int n);   /* ack=1: espera n consumos */

/* consumo.h — usado pelo consumidor */
int consumo_entrar(int idx, int bloqueante);   /* pega a vez na estrutura */
int consumo_sair(int idx);                     /* devolve a vez */
int consumo_registrar(int idx);                /* +1 no total da estrutura */
int consumo_confirmar(pid_t produtor);         /* confirmação ao produtor */
```

## Como funciona
- **Contadores:** segmento shm com `long[P+1]`, protegido por um semáforo
  (mutex) com `SEM_UNDO`. Assim, um consumidor morto no `shutdown` dentro
  da seção crítica não trava os demais. É o mesmo contador nos dois
  paradigmas.
- **Vez do consumidor:** um semáforo por estrutura (valor inicial 1, com
  `SEM_UNDO`). O consumidor faz P antes de consumir e V ao terminar; se
  for morto no `shutdown`, o kernel devolve a vez.
- **Confirmação (ack=1):** o consumidor envia `SIGRTMIN` com `sigqueue` ao
  PID do produtor. Sinais de tempo real entram em fila, então nenhuma
  confirmação se perde. O produtor conta as confirmações com `sigwaitinfo`.
  O `consumo_init` bloqueia esse sinal no mpmc, e todos os filhos herdam a
  máscara, então nenhum processo morre por uma confirmação inesperada.

## Testes
    make test-consumidor

Cobrem: ack=2 com falta de mensagens, ack=1 bloqueando, produtor esperando
confirmação, 4 consumidores concorrentes (1000 mensagens) sem condição de
corrida, vez do consumidor (ordem de chegada, sem dividir e travar), erros
de parâmetro, remoção dos recursos e os exemplos 3.1, 3.2 e 3.3 do
enunciado, além da verificação de que não sobra recurso IPC.
