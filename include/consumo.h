#ifndef CONSUMO_H
#define CONSUMO_H

#include <signal.h>
#include <sys/types.h>




















#define CONSUMO_SINAL_ACK (SIGRTMIN)





int consumo_init(int P);



int consumo_estruturas(void);


int consumo_registrar(int idx);


long consumo_total(int idx);








int consumo_entrar(int idx, int bloqueante);
int consumo_sair(int idx);



int consumo_destroy(void);




int consumo_confirmar(pid_t produtor);



int consumo_preparar_confirmacao(void);


int consumo_aguardar_confirmacoes(int n);

#endif
