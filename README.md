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

## Equipe
| Integrante | Responsabilidade |
|---|---|
| Nikolas | Processo principal, shell e integração |
| Maria | Memória compartilhada e semáforos |
| Gabriel | Troca de mensagens |
| Marco | Produtores |
| Ana | Consumidores e testes |

## Status
- [ ] Interfaces definidas
- [ ] Módulo shm
- [x] Módulo msg (transporte e ciclo de vida; ver documentação específica)
- [ ] Produtor / Consumidor
- [ ] Processo principal
- [x] Integração e testes
- [ ] Shutdown e limpeza de IPC

## Limpeza de IPC (se o programa travar)
    ipcs
    ipcrm -q ID_DA_FILA_DA_EXECUCAO

Remova somente recursos da execução identificada, não todas as filas do usuário.

## Entrega do integrante 3

O transporte por filas tem testes independentes dos módulos ainda pendentes:

```sh
make test-msg-all
make sanitize-msg
```

Consulte [o contrato, histórico TDD e guia de integração](docs/modulo-msg.md).
As ferramentas de métricas e seu comando de execução estão documentados ali.
ACK, striped, metadados gerados pelo produtor e totais consumidos continuam
com os integrantes responsáveis. O `make` da aplicação completa ainda depende
das declarações e implementações de produtores/consumidores; os substitutos
usados na suíte de integração não fazem parte do executável de produção.
