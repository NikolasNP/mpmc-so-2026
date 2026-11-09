#ifndef MPMC_STUBS_H
#define MPMC_STUBS_H

/* Somente o alvo de teste usa estas declarações. Os colegas continuam
 * responsáveis pelas interfaces e implementações de produção. */
int produtor_executar(int P, int paradigma, int idx, int n_msgs, int ack);
int consumidor_executar(int paradigma, int idx, int n_msgs, int ack);

#endif
