#!/bin/sh
# Testes de ponta a ponta do mpmc (paradigmas 1 e 2) com os exemplos do enunciado.
# Rodar com: make test-consumidor   (ou: sh tests/test_mpmc_consumidor.sh ./mpmc)

MPMC=${1:-./mpmc}
falhas=0

checa() {   # checa "nome" "saida" "padrao"
    if printf '%s\n' "$2" | grep -q -- "$3"; then
        echo "  ok   $1"
    else
        echo "  FALHA $1 (esperava: $3)"; falhas=$((falhas + 1))
    fi
}

conta_ipc() { ipcs -q -m -s | grep -c " $(id -un) "; }

ipc_antes=$(conta_ipc)

echo "exemplo 3.2: dois produtores, troca de mensagens"
saida=$({ echo "produz 3 2 1 &"; echo "consome 2 2 1 &"; echo "consome 2 2 1 &"
          sleep 0.3; echo "produz 2 5 2 &"; sleep 0.5; echo shutdown; } | timeout 10 "$MPMC" 2 2)
checa "fila 3 inexistente" "$saida" "fila 3 nao existe"
checa "dois consumidores terminam" "$(printf '%s\n' "$saida" | grep -c 'terminou: 2')" "^2$"
checa "4 consumidas na estrutura 2" "$saida" "estrutura 2: 4 mensagens consumidas"
checa "tempo de operacao impresso" "$saida" "tempo de operacao"

echo "exemplo 3.3: cinco produtores, striped"
saida=$({ echo "produz 0 15 2 &"; sleep 0.2; echo "consome 2 3 1 &"; echo "consome 1 2 1 &"
          echo "produz 3 2 1 &"; sleep 0.5; echo shutdown; } | timeout 10 "$MPMC" 5 2)
checa "3 consumidas na estrutura 2" "$saida" "estrutura 2: 3 mensagens consumidas"
checa "2 consumidas na estrutura 1" "$saida" "estrutura 1: 2 mensagens consumidas"
checa "produtor com ack=1 fica esperando" "$saida" "aguardando consumo"
checa "produtor nao e liberado" "$(printf '%s\n' "$saida" | grep -c 'foram consumidas')" "^0$"

echo "consome com ack=2 e mensagens insuficientes"
saida=$({ echo "produz 1 3 2 &"; sleep 0.2; echo "consome 1 5 2 &"; sleep 0.3; echo shutdown; } \
        | timeout 10 "$MPMC" 1 2)
checa "erro informa quantas consumiu" "$saida" "consumidas 3 de 5"

echo "produtor com ack=1 e liberado apos o consumo"
saida=$({ echo "produz 1 4 1 &"; sleep 0.2; echo "consome 1 4 1 &"; sleep 0.3; echo shutdown; } \
        | timeout 10 "$MPMC" 1 2)
checa "produtor recebe as 4 confirmacoes" "$saida" "todas as 4 mensagens foram consumidas"

echo "shutdown com consumidor bloqueado"
saida=$({ echo "consome 1 2 1 &"; sleep 0.2; echo shutdown; } | timeout 10 "$MPMC" 1 2)
checa "shutdown termina o consumidor" "$saida" "consumidor pid="
checa "nada consumido" "$saida" "estrutura 1: 0 mensagens consumidas"

for par in 1 2; do
    echo "paradigma $par: dois consumidores de 2 com 3 mensagens"
    saida=$({ echo "consome 1 2 1 &"; sleep 0.1; echo "consome 1 2 1 &"; sleep 0.1
              echo "produz 1 3 2 &"; sleep 0.5; echo shutdown; } | timeout 10 "$MPMC" 1 $par)
    checa "um consumidor termina (nao dividem e travam)" \
          "$(printf '%s\n' "$saida" | grep -c 'terminou: 2')" "^1$"
    checa "3 consumidas" "$saida" "estrutura 1: 3 mensagens consumidas"
done

echo "exemplo 3.1: quatro produtores, memoria compartilhada"
saida=$({ echo "produz 3 2 1 &"; echo "consome 2 2 1 &"; sleep 0.2; echo "produz 2 5 1 &"
          sleep 0.5; echo shutdown; } | timeout 10 "$MPMC" 4 1)
checa "consumidor termina com 2" "$saida" "terminou: 2"
checa "2 consumidas na estrutura 2" "$saida" "estrutura 2: 2 mensagens consumidas"
checa "produtores ficam esperando" "$(printf '%s\n' "$saida" | grep -c 'aguardando consumo')" "^2$"

echo "recursos IPC"
checa "nenhum recurso IPC sobrando" "$(conta_ipc)" "^$ipc_antes$"

echo
if [ "$falhas" -eq 0 ]; then echo "TUDO OK"; else echo "FALHOU ($falhas falha(s))"; exit 1; fi
