# Módulo de mensagens — integrante 3

Branch de trabalho: `feat/message-queues`. Nenhum commit na `main`.

## Contrato e fronteiras

`msg_init`, `msg_destroy`, `msg_send` e `msg_receive` retornam zero em sucesso
ou -1 com `errno`. O módulo oferece transporte; geração dos dados, lotes,
striped, ACK, contadores e tempos pertencem aos demais integrantes.

Inicializar antes de `fork`, usar os índices 1..P e finalizar no pai.
O estado será privado ao módulo. `MSG_BLOQUEANTE` e `MSG_NAO_BLOQUEANTE`
controlam a operação IPC, não a confirmação de consumo.

## Testes e evolução

Executar `make test-msg`. Cada cenário roda em processo isolado, com prazo
máximo de 10 segundos. Um supervisor registra os IDs criados para remover
somente as filas do teste, inclusive em falhas. Não é usado `ipcrm -a`.

### 1. Inicialização — testes primeiro

Resultados esperados: três filas distintas com permissão 0600; `EINVAL`
para quantidade inválida; `EALREADY` para repetição; `ENOMEM` para falha de
alocação; rollback e preservação de `ENOSPC` na terceira criação.

Estado RED: a API foi declarada e os testes foram escritos antes da
implementação. A ausência de `msg_init` deve impedir a vinculação inicial.

Estado GREEN: `make test-msg` aprova os cinco cenários. `msg_init` usa
`IPC_PRIVATE`, guarda estado privado e faz rollback. Auxiliares pequenos
separam criação, remoção de uma fila, limpeza e retorno de erro. Falhas na
limpeza conservam IDs para a futura operação pública `msg_destroy`.

### 2. Remoção — testes primeiro

Esperado: remoção completa, idempotência, reinicialização, `EPERM` no filho,
aceitação de remoção externa e continuação após `EACCES`. Uma falha de
rollback deve conservar `ENOSPC` e permitir nova tentativa de limpeza.
Estado RED: `make test-msg` falha na vinculação de `msg_destroy`, ainda ausente.

Estado GREEN: os dez cenários de criação e remoção passam. `msg_destroy`
reutiliza a limpeza privada, limita a destruição ao PID inicializador e
permite repetir a remoção. Não instala sinais nem registra `atexit`: o
principal controla o encerramento fora dos handlers.

### 3. Envio — testes primeiro

Esperado: preservar campos, tamanho e ordem; isolar filas; validar argumentos;
rejeitar estado inativo ou limpeza pendente; retornar `EAGAIN` em fila cheia,
`EINTR` em interrupção e erro em fila removida. Verificar bloqueio até haver
espaço e liberação após remoção. O recebimento de referência usa diretamente
o IPC do sistema, para não depender da futura função do módulo.
Estado RED: a vinculação de `msg_send`, ainda ausente, falha.

Estado GREEN: os 18 cenários passam. `msg_send` faz validação compartilhável,
usa envelope zerado e copia somente os campos definidos. O tipo é 1 e o
tamanho enviado é `sizeof(mensagem_t)`, sem o `long`. Não repete `EINTR`,
não gera metadados, não aloca por envio e não implementa confirmação de consumo.

### 4. Recebimento e concorrência — testes primeiro

Esperado: campos e ordem preservados, validação, `ENOMSG`, `EINTR`, bloqueio,
remoção e estado de limpeza pendente. Payload curto é consumido com `EPROTO`;
payload grande permanece na fila com `E2BIG`. Em ambos, a saída fica intacta.
Somente o tipo 1 é recebido. O teste concorrente usa dois emissores, quatro
receptores e 1024 mensagens, validando unicidade pelo par PID/sequência.
Estado RED: a vinculação de `msg_receive`, ainda ausente, falha.

Estado GREEN: os 30 cenários passam, incluindo a transferência concorrente.
`msg_receive` recebe primeiro em um envelope local, verifica o tamanho e só
então atualiza a saída. Reutiliza validação e conversão do modo de bloqueio.
As filas do kernel coordenam os processos; não há locks adicionais nem polling.

### 5. Integração mínima — testes primeiro

Executar `make test-msg-integration`. O executável de teste usa o principal
real e substitutos que abortam se produtores/consumidores forem chamados;
nenhuma implementação fictícia entra no programa de produção.

Esperado: criar duas filas e removê-las em shutdown, EOF e SIGINT; não criar
filas no paradigma 1; isolar duas instâncias; retornar status 1 em falha de
criação ou limpeza. A limpeza tenta novamente uma vez após erro e mantém o
status de falha para não esconder o incidente. Falha do rollback é retomada
antes da saída. Os testes registram IDs e limpam somente os próprios recursos.
Estado RED: o principal ainda não chama o módulo, portanto não cria as duas
filas esperadas nem reporta as falhas injetadas.

Estado GREEN: os oito testes do principal passam. Os auxiliares
`inicializar_filas_msg` e `limpar_filas_msg` isolam o ciclo de vida do
paradigma 2. `shutdown_sistema` propaga o status da limpeza. Os pontos do
paradigma SHM e as implementações dos integrantes 4/5 permanecem pendentes.

## Verificação reproduzível

Pré-requisitos: Linux com IPC System V, GCC, Clang, Make e Python 3.
Os testes funcionais usam apenas ferramentas do sistema. Para as métricas,
instalar as versões fixadas em ambiente isolado, sem modificar o Python global:

```sh
python3 -m venv /tmp/mpmc-msg-tools
/tmp/mpmc-msg-tools/bin/pip install -r tests/msg-quality-requirements.txt
make test-msg-all
make sanitize-msg
make quality-msg MSG_PYTHON=/tmp/mpmc-msg-tools/bin/python \
    MSG_CLANG_TIDY=/tmp/mpmc-msg-tools/bin/clang-tidy
```

`sanitize-msg` executa AddressSanitizer e UndefinedBehaviorSanitizer nas duas
suítes. LeakSanitizer não funciona sob ptrace; nesta entrega foi necessário
executar o alvo fora do rastreamento do sandbox, sem desativar o sanitizador.
O supervisor C usa `_exit` nos casos isolados: a verificação de filas vazadas
é explícita, não depende do LeakSanitizer. A integração encerra normalmente.

`quality-msg` executa o analisador estático do GCC e produz
`build/msg-quality.md`: McCabe pelo Lizard, complexidade cognitiva pelo
clang-tidy e chamadas diretas pela AST do Clang. Limite 10 para cada função
do módulo e para os dois auxiliares novos de integração. O principal e shell
preexistentes não são reestruturados. Fan-in inclui os chamadores presentes
em produção; os colegas ainda adicionarão chamadas ao transporte.

As funções públicas representam quatro responsabilidades. Criação/remoção
compartilham somente os auxiliares necessários à recuperação de erros;
envio/recebimento compartilham validação e tradução do modo. O módulo depende
dos tipos comuns e da libc/IPC; não depende de shell, produtores, consumidores
ou SHM. Acesso à fila é O(1); inicialização e limpeza são O(P). Não há alocação
por mensagem, espera ocupada nem troca de complexidade por microfunções sem propósito.

## Guia de integração para os colegas

1. O pai chama `msg_init(P)` uma única vez antes dos `fork`s. O principal já
   contém essa conexão no paradigma 2. O uso atual supõe `fork`, sem `exec`.
2. O produtor monta `mensagem_t`, escolhe um índice 1..P e chama `msg_send`.
   O número sequencial é do emissor; o módulo não mantém contadores.
3. O consumidor chama `msg_receive` uma vez por mensagem. Para `ack=1`, pode
   escolher modo bloqueante; para `ack=2`, não bloqueante e contar sucessos
   até atingir a quantidade ou receber `ENOMSG`.
4. Um envio bem-sucedido significa entrada na fila, não confirmação de consumo.
   O protocolo de ACK é dos integrantes 4/5; não colocar confirmações com tipo
   1 nas filas de dados. Esta API não oferece transporte de ACK.
5. O pai encerra/recolhe os filhos e chama `msg_destroy`. Nenhuma função do
   módulo deve ser chamada em handler de sinal. Filhos não podem destruir filas.

Exemplo de uso no fluxo normal de um consumidor, depois de preencher o índice:

```c
mensagem_t recebida;
if (msg_receive(indice, &recebida, MSG_NAO_BLOQUEANTE) == 0) {
    /* Registrar consumo e emitir ACK conforme o protocolo da equipe. */
} else if (errno == ENOMSG) {
    /* Informar quantas mensagens deste comando já foram consumidas. */
} else {
    /* Tratar EINTR, encerramento ou falha de comunicação no chamador. */
}
```

### Erros e limites

| Condição | Resultado |
|---|---|
| P <= 0, ponteiro nulo ou modo inválido | `EINVAL` |
| Inicialização repetida ou limpeza ainda pendente | `EALREADY` em `msg_init` |
| Módulo inativo ou em limpeza | `ENODEV` no transporte |
| Índice fora de 1..P | `ENOENT` |
| Envio não bloqueante em fila cheia | `EAGAIN` |
| Recebimento não bloqueante sem dado | `ENOMSG` |
| Operação interrompida por sinal | `EINTR`, sem repetição automática |
| Destruição por filho | `EPERM` |
| Payload curto | `EPROTO`; mensagem retirada, saída preservada |
| Payload longo | `E2BIG`; mensagem mantida, saída preservada |
| Fila removida | `EIDRM` em operação bloqueada, ou `EINVAL` ao usar ID já inválido |
| Falhas de criação, alocação, permissões e remoção | `errno` correspondente preservado |

Validação do transporte: estado, índice, ponteiro e modo, nessa ordem.
Não inspecionar `errno` após sucesso. Uma remoção incompleta mantém a instância
em limpeza pendente até `msg_destroy` concluir; nenhum recurso é esquecido.

A capacidade das filas é a do sistema operacional, sem alteração de sysctls.
O módulo usa uma instância privada por processo e não oferece sincronização
entre threads. Processos criados por `fork` herdam a mesma referência aos
recursos; execuções independentes criam recursos distintos. IPC não é removido
automaticamente pelo kernel quando um processo morre: SIGKILL e falhas
irrecuperáveis de permissão ficam fora da garantia de encerramento controlado.
Não usar `ipcrm -a`; em recuperação manual, identificar somente as filas
pertencentes à execução em `ipcs -q` e remover o ID específico com `ipcrm -q ID`.

Referências: [msgget](https://man7.org/linux/man-pages/man2/msgget.2.html),
[msgsnd/msgrcv](https://man7.org/linux/man-pages/man2/msgop.2.html),
[msgctl](https://man7.org/linux/man-pages/man2/msgctl.2.html).

## Evidências da entrega

Validação em Linux, GCC 13.3.0 e Clang 18.1.3:

| Verificação | Resultado |
|---|---|
| Testes do módulo (`make test-msg`) | 30 cenários aprovados |
| Integração mínima (`make test-msg-integration`) | 8 cenários aprovados |
| AddressSanitizer + UndefinedBehaviorSanitizer | Os mesmos 38 cenários aprovados |
| GCC `-fanalyzer`, avisos tratados como erros | Sem diagnósticos no módulo |
| Maior McCabe nas funções entregues | 7, limite 10 |
| Maior complexidade cognitiva | 6, limite 10 |
| Maior fan-out direto nas funções entregues | 5 |
| Recursos IPC após os testes | Nenhuma fila remanescente observada |

As medidas por função estão em [qualidade-msg.md](qualidade-msg.md), geradas
pelo mesmo comando reproduzível. Não são métricas de todo o trabalho: o `main`
preexistente já tinha McCabe 15 e tem 16 com a verificação da inicialização;
refatorar o interpretador/controle principal pertence ao integrante 1.

Os commits alternam `test(msg)` (RED) e `feat(msg)` (GREEN) para cada operação
pública e para a integração. Os auxiliares privados acompanham a operação que
os utiliza. A configuração das análises e esta documentação constituem um
incremento final separado. Consulte `git log --reverse --oneline main..HEAD`.

A branch permanece `feat/message-queues`, sem merge nem publicação. ACK,
striped, geração de metadados e totais consumidos não foram implementados.
Os testes de integração validam o ciclo de vida, não o programa MPMC completo.
