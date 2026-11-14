## Operação da esteira

Este repositorio visa impementar a operação a esteira usando uma maquina de estdos 


### sensores
1. capacitivo /indutivo(alto)
2. encoder(alto)
3. proximidade(alto)
4. fim de curso(alto)
5. fim de curso baixo(baixo)


### estados

1. *aguarda* nesse estado a esteira aguarda peça
2. *valida* confere sensores
3. *avança* pulsos em velocidade cruzeiro
4. *desacelera* rampa de step

5. *posiciona* d atingida
5. *pronto* sensor de  fim de curso em nivel alto. 


```mermaid
   stateDiagram-v2
    [*] -->aguarda
   aguarda -->valida: capacitivo (sim)

   valida --> avança: encoder (Sim)

    avança --> desacelera: fim de curso (Sim)

    desacelera --> posiciona: Esteira Parada
    
    posiciona --> pronto: UR Concluido / Fim de Ciclo  
```