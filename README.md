# MPMC — Múltiplos Produtores / Múltiplos Consumidores

Trabalho Prático 02/2026 — Sistemas Operacionais (UnB/CIC) — Prof. Alba Melo

## Descrição
Sistema com múltiplos produtores e consumidores implementado em C sobre
IPC Unix, em dois paradigmas:
1. Memória compartilhada + semáforos (shm/sem), segmentos de 2048 bytes
2. Troca de mensagens (filas msg)

## Estrutura
- `src/mpmc.c`        — processo principal e laço de comandos (`>>`)
- `src/shell.c`       — leitura e validação de comandos
- `src/shm_mod.c`     — módulo de memória compartilhada + semáforos
- `src/msg_mod.c`     — módulo de filas de mensagens
- `src/produtor.c`    — lógica do processo `produz`
- `src/consumidor.c`  — lógica do processo `consome`
- `src/consumo.c`     — total consumido por estrutura, vez do consumidor e confirmação (ack)
- `include/common.h`  — constantes e estruturas compartilhadas
- `docs/`, `tests/`   — documentação e roteiros de teste

## Compilação
    make
    make clean

## Uso
    ./mpmc p paradigma &
    >> produz p n_msgs ack &
    >> consome p n_msgs ack &
    >> shutdown

- `p`: número de produtores (= número de buffers)
- `paradigma`: 1 = memória compartilhada, 2 = troca de mensagens
- `ack`: 1 = espera confirmação/bloqueia, 2 = não espera

### Lançando com `&`
O enunciado permite lançar o mpmc com ou sem `&`. Sem `&`, os comandos
são digitados direto no prompt `>>`. Com `&`, o processo vai para segundo
plano e o Unix o suspende ao tentar ler o terminal (`Stopped (tty input)`,
sinal SIGTTIN). Basta trazê-lo de volta com `fg` para digitar os comandos:

    $ ./mpmc 4 1 &
    [1]+  Stopped (tty input)     ./mpmc 4 1
    $ fg
    >> produz 3 2 1 &

Também é possível mandar os comandos por um pipe, sem terminal:

    { echo "produz 1 3 2"; sleep 1; echo shutdown; } | ./mpmc 2 2

O `&` no fim de `produz`/`consome` é aceito e ignorado: o processo filho
sempre roda em paralelo e o mpmc volta ao `>>` na hora.

## Testes
    make test-consumidor   # consumidor, ack, vez do consumidor, exemplos do enunciado
    make test-shm          # memória compartilhada
    make test-msg-all      # filas de mensagens

## Documentação dos módulos
- [Processo principal](docs/processo-principal.md)
- [Memória compartilhada](docs/modulo-shm.md)
- [Troca de mensagens](docs/modulo-msg.md)
- [Produtor](docs/modulo-produtor.md)
- [Consumidor](docs/modulo-consumidor.md)

## Equipe
| Integrante | Responsabilidade |
|---|---|
| Nikolas | Processo principal, shell e integração |
| Maria | Memória compartilhada e semáforos |
| Gabriel | Troca de mensagens |
| Marco | Produtores |
| Ana | Consumidores e testes |

## Status
- [x] Interfaces definidas
- [x] Módulo shm
- [x] Módulo msg (transporte e ciclo de vida; ver documentação específica)
- [x] Produtor / Consumidor
- [x] Processo principal
- [x] Integração e testes
- [x] Shutdown e limpeza de IPC

## Limpeza de IPC (se o programa travar)
O `shutdown` (ou Ctrl+C) remove tudo. Se o mpmc for morto com `kill -9`,
podem sobrar filas, segmentos de memória compartilhada e semáforos:

    ipcs -q -m -s
    ipcrm -q ID_DA_FILA        # filas (paradigma 2)
    ipcrm -m ID_DO_SEGMENTO    # segmentos (paradigma 1 e contadores)
    ipcrm -s ID_DO_SEMAFORO    # semáforos (paradigma 1 e contadores)

Remova somente recursos da execução identificada, não todos os do usuário.

## Entrega do integrante 3

O transporte por filas tem testes independentes dos demais módulos:

```sh
make test-msg-all
make sanitize-msg
```

Consulte [o contrato, histórico TDD e guia de integração](docs/modulo-msg.md).
As ferramentas de métricas e seu comando de execução estão documentados ali.
ACK, striped, metadados gerados pelo produtor e totais consumidos ficam nos
módulos de produtor e consumidor. Os substitutos usados na suíte de
integração não fazem parte do executável de produção.
