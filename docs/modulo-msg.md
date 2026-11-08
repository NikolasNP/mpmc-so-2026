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
