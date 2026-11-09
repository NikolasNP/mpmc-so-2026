# Módulo produtor (Integrante 4 — Marco)

Executa o comando `produz p n_msgs ack` no processo filho criado pelo mpmc.

## Arquivos
- `include/produtor.h`, `src/produtor.c`

## Interface
```c
int produtor_executar(int P, int paradigma, int p_idx, int n_msgs, int ack);
```

## Comportamento
- Cada mensagem leva o PID do produtor, o número sequencial (1..n_msgs) e
  o horário de envio (`CLOCK_REALTIME`).
- `p > 0`: as n_msgs vão para a estrutura p.
- `p = 0` (striped): a mensagem i vai para a estrutura `((i-1) % P) + 1`,
  ou seja, 1, 2, …, P, 1, 2, …
- O envio sempre bloqueia se o buffer/fila estiver cheio.
- `ack = 1`: depois de enviar tudo, imprime `aguardando consumo` e espera
  uma confirmação por mensagem (sinal `SIGRTMIN` enviado pelo consumidor,
  ver [modulo-consumidor.md](modulo-consumidor.md)). Ao receber todas,
  imprime `todas as n mensagens foram consumidas` e termina.
- `ack = 2`: termina assim que envia a última mensagem.

Os paradigmas são tratados por `envia_mensagem()`: `shm_send` (paradigma 1)
ou `msg_send` (paradigma 2), os dois em modo bloqueante.
