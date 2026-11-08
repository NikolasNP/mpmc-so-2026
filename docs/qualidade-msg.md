# Qualidade do módulo msg

Lizard 1.25.1; clang-tidy 23.1.4. Limites: 10.

Fan-in: chamadores diretos distintos no código de produção atual. Fan-out: funções chamadas diretamente, incluindo libc/IPC, sem a expansão de errno.

| Função | McCabe | Cognitiva | Fan-in | Fan-out | Chamadas |
|---|---:|---:|---:|---:|---|
| `falhar` | 1 | 0 | 5 | 0 | — |
| `remover_fila` | 5 | 5 | 1 | 1 | msgctl |
| `limpar_recursos` | 5 | 5 | 2 | 3 | falhar, free, remover_fila |
| `criar_filas` | 3 | 3 | 1 | 1 | msgget |
| `msg_init` | 5 | 4 | 1 | 5 | calloc, criar_filas, falhar, getpid, limpar_recursos |
| `msg_destroy` | 3 | 2 | 1 | 3 | falhar, getpid, limpar_recursos |
| `validar_operacao` | 7 | 6 | 2 | 1 | falhar |
| `flags_operacao` | 2 | 1 | 2 | 0 | — |
| `msg_send` | 2 | 1 | 0 | 3 | flags_operacao, msgsnd, validar_operacao |
| `msg_receive` | 4 | 3 | 0 | 4 | falhar, flags_operacao, msgrcv, validar_operacao |
| `limpar_filas_msg` | 4 | 3 | 2 | 2 | msg_destroy, perror |
| `inicializar_filas_msg` | 3 | 2 | 1 | 3 | limpar_filas_msg, msg_init, perror |

Escopo dos limites: módulo msg e dois auxiliares novos do principal. O shell e as funções preexistentes não são reestruturados nesta entrega.
