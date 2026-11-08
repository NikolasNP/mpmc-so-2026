#ifndef MPMC_STUBS_H
#define MPMC_STUBS_H

/* Somente o alvo de teste usa estas declarações. Os colegas continuam
 * responsáveis pelas interfaces e implementações de produção. */
void produtor_executar(int paradigma, int idx, int n_msgs, int ack);
void consumidor_executar(int paradigma, int idx, int n_msgs, int ack);

#endif
