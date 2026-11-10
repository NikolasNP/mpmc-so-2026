#ifndef MPMC_STUBS_H
#define MPMC_STUBS_H



int produtor_executar(int P, int paradigma, int idx, int n_msgs, int ack);
int consumidor_executar(int paradigma, int idx, int n_msgs, int ack);

#endif
