# Busca e validação da cobertura nativa

Na raiz, use as ROMs locais já autenticadas pelo setup e as saídas aceitas em
`generated/<jogo>/<sha>/`. Feche os jogos antes de medir. No Windows, os comandos
abaixo mantêm os relatórios em memória.

```powershell
python tools/oracle/rom_sweep.py all --check-generation
$lote = python tools/oracle/rom_sweep.py all --gaps | ConvertFrom-Json
if ($LASTEXITCODE) { throw 'Lote incompleto' }
$jogo = $lote.games.mk1
$jogo.fetch_cover.by_route
$jogo.main.frontier.observed
$jogo.main.frontier.guards
$jogo.main.frontier.candidates | Select-Object -First 3 pc, family, seed_routes, static_path
$jogo.roms.PSObject.Properties.Value | Sort-Object { $_.nature.unknown } -Descending |
    Select-Object path, region, nature, largest_unknown_half_open
```

Para investigar uma hipótese, limite o lote ao jogo e aos controles pertinentes.
Por exemplo, `python tools/oracle/rom_sweep.py mk1 --cabinet service --seconds 6`.
O padrão são quatro segundos em cada uma de seis rotas. As rotas de jogo exigem
ao menos quatro segundos. Use `rom_inventory.py` com `--observe` e `--audio`
para repetir uma rota com coletas independentes.

## Ordem de investigação

1. Comece por `frontier.observed` e por `audio.<rota>.fetches_outside_strict_bodies`.
   Reproduza o primeiro desvio com as mesmas entradas, CMOS e revisão. Confira
   unidade de endereço, banco, variante da instrução e origem dos bytes.
2. Em `guards`, a execução chegou ao PC. Verifique se tomou o ramo que rejeita.
   O endereço sozinho não resolve a condição. Preserve a proteção até provar
   a semântica e comparar o estado no mesmo instante do Original.
3. Em `candidates` e `guard_candidates`, `static_path` é um caminho mínimo
   no grafo estático a partir de um PC visto em `seed_routes`. Só o ponto
   inicial foi observado. Chamadas podem consumir parâmetros em linha. Confira
   leituras como dados e palavras `DW` antes de propor um destino. Saltos
   indiretos sem alvo conhecido e código em RAM podem escapar deste grafo.
4. Por chip, `unknown_ranges_half_open` usa bytes físicos [início, fim).
   Priorize os maiores intervalos. No DCS, siga os leitores de comandos,
   os limites de amostras e as cópias para memória de programa. Uma varredura
   de checksum ou uma leitura genérica não prova a função do byte.
5. Acrescente fatos de endereços ou estenda o gerador da CPU. Mantenha
   comportamento de hardware no modelo do dispositivo. Gere com o setup local,
   valide a procedência e compare estado, ciclos, IRQs, barramento, vídeo e
   áudio nas rotas pertinentes. Atualize hashes de aceitação somente após
   validar a mudança. O modo `--check-generation` refaz o C++ em memória,
   compara byte a byte com a instalação e verifica os hashes registrados.
   Ele não compila o jogo nem altera a instalação.

O princípio de [redução do conjunto de entradas do AFL++](https://aflplus.plus/docs/fuzzing_in_depth/#b-making-the-input-corpus-unique)
foi adaptado aos controles da placa. `fetch_cover.replay` é o menor subconjunto
das rotas medidas que conserva os PCs TMS e as variantes de áudio (banco ou página,
PC e palavra). O cálculo é exato para as seis rotas disponíveis. Não use essa
redução para dispensar testes de ordem, estados, transições, temporização ou
leituras de dados. O inventário completo sempre usa todas as rotas pedidas.

## Medição local de 31/12/2026

Windows, Ryzen 7 5700X3D, 8 núcleos e 16 threads, 32 GiB. A coleta usa um processo
do Original por jogo e rota, com áudio e TMS simultâneos. A análise roda uma
vez por jogo. As duas etapas respeitam as reservas de memória de `in_parallel`.
O Original usado tem SHA-256 iniciado por `84b690dad588`. O JSON registra
as identidades completas. Na rodada de seis rotas com intervalos após o
trabalho no DCS e na U3, 46,75 s no total, incluindo 41,50 s para coleta.

| Programa (início do SHA-256) | PCs TMS vistos | Variantes de áudio | PCs com proteção vistos | Alvos estáticos sem corpo | Bytes desconhecidos / físicos |
|---|---:|---:|---:|---:|---:|
| MK1 5.0 T-Unit `ae1e5b310c6e` | 5.860 | 2.134 | 3 | 9 | 166.768 / 8.126.464 |
| MK2 L3.1 `45b3285496db` | 5.951 | 1.882 | 12 | 5 | 857.940 / 16.777.216 |
| MK3 2.1 `1bc7a53a023f` | 3.815 | 1.676 | 0 | 7 | 834.292 / 24.117.248 |

Nenhum acesso de instrução observado ficou sem corpo nas rotas medidas. Restam
1.859.000 bytes de função desconhecida, incluindo 33.080 no DCS. Classificação
física inclui dados e sobreposições. A contagem de instruções geradas também
não mede equivalência de execução.

### DCS e rotas mais longas

```powershell
python tools/oracle/rom_inventory.py mk2 --cabinet play-down --audio 6
python tools/oracle/rom_inventory.py mk3 --cabinet dcs-play --audio 29
python tools/oracle/test_mk2_dcs.py
python tools/oracle/test_mk2_dcs.py --optimized
python tools/oracle/verify_dcs.py
python tools/oracle/verify_dcs.py --factory
python tools/oracle/verify_dcs.py --states
python tools/oracle/verify_dcs.py --device
python tools/oracle/test_mk1_u3.py
python tools/oracle/mk1_oracle.py service
python tools/oracle/mk1_oracle.py service --service-slices 3
python tools/oracle/mk1_oracle.py service --service-slices 4
python tools/oracle/mk1_oracle.py normal
```

O inventário segue o diretório de U2 até o fim de cada comando. Os ponteiros
selecionam o chip e o início de cada fluxo. O leitor de comprimentos usa as
tabelas das próprias ROMs para consumir os campos de cada quadro. A próxima
referência só limita a leitura. O cálculo exclui os espaços entre fluxos,
as leituras antecipadas e o restante do último chip. A descrição de formato
do [DCSExplorer](https://github.com/mjrgh/DCSExplorer) orientou a investigação.

| DCS | Fluxos | Quadros estruturais | Bytes dos fluxos | Bytes sem classificação |
|---|---:|---:|---:|---:|
| MK2 | 439 | 78.192 | 3.087.019 | 14.716 |
| MK3 | 538 | 88.997 | 4.049.970 | 18.364 |

O leitor C++ e uma sonda independente em Python coincidiram nos limites dos
167.189 quadros. Em seis segundos de MK2, 1.428 intervalos lidos pelo DSP
coincidiram com janelas possíveis de reabastecimento em 14 fluxos. Houve uma
observação apenas do cabeçalho. Na rota de 29 s do MK3 foram 3.318 intervalos
em 13 fluxos. Esse teste de limites não estabelece a ordem de reprodução.

No MK2 o primeiro desenho ocorre após o pedido do quadro 64 e antes de sua
aplicação no quadro 65. O replay consulta os pedidos anteriores e exige que
cada leitura de porta durante o boot e o estado físico na entrega coincidam
com a inicialização protegida. A última solicitação fica pendente para o
próximo quadro. Rotas que se separam antes da entrega reiniciam individualmente.

A receita de 142 quadros de `test_mk2_dcs.py` e a variante com a primeira ficha
no quadro 65 foram conferidas integralmente com `replay_reference.compare`.
Os pontos finais foram `ff808010` no ciclo 16.250.001 e `ff804050` no ciclo
16.250.010. Em cada rota coincidiram CPU34, memórias, estado terminal DSP/DCS,
rasters 50, 120 e 142, 81.251 amostras DAC, 124.801 float32 a 48 kHz e 124.801
PCM16. O teste da árvore confere os SHA-256 dessas comparações em compilação
diagnóstica `-O0` e com `--optimized` em `-O2`. No Windows, a segunda opção
reaproveita os objetos da bateria `fast` e compila a janela com Unicode
separadamente. A verificação otimizada levou 28,15 s com o cache aquecido.
O build comum do replay a frio excedeu 30 s em `mk2_task_batch.cpp`.
Para medir de novo o Original, use as duas receitas JSON
com `tools/mk2/replay.py --original --cycles 16250000 --report` em pasta temporária.

O comparador de 29 s do MK3 aplica as 20 mudanças de controle observadas no
Original. Usa perfil de jogo no TMS e estrito no DCS. Compara em ordem cada
leitura da ROM comutada e da faixa DM 0xc00–0xddf, inclusive horário em ns,
endereço, PC e valor. Foram 590.995 e 902.162 leituras, respectivamente.
O inventário de PM inclui 59 novos pares na página interna e 16 na imagem
externa principal. A conferência do conjunto de 1.849 pares de PM deixa em
aberto a comparação instrução a instrução.

No anel do DMADAC coincidiram 902.160 amostras, 558.002 não nulas. O replay
avança a fila do DAC até cada transferência e descarta a cauda ao desabilitar
o dispositivo. O reamostrador compartilhado produziu 1.392.001 amostras mono
float32 a 48 kHz idênticas às de `:mono`, incluindo a amostra zero.

O player e o replay agora usam `native/mk3/mk3_speaker.hpp`. A fila atravessa
quadros e a limpeza dos blocos de observação. O silêncio passa pelo reamostrador
uma só vez. O player em perfil de jogo coincidiu nas 1.392.001 amostras mono
e no PCM16 calculado a partir delas com o ganho de apresentação de 16,6 dB,
sem atuação do limitador. O SHA-256 dos pares float32/PCM16 foi
`d451a78e5cfd4bf5de9dd370bcbb84a814d23165a17bd009a14f0571877eed2b`.
A sonda levou 42,13 s incluindo geração do player em 0,41 s, builds incrementais
de 5,24 s (player) e 15,83 s (replay), coleta e comparações. O player levou
3,69 s sem janela. Com antecipação, os mesmos pares coincidiram.

Na verificação final, a lista do compilador (`-MM`) cobriu 55 dependências,
sem fonte nativa ausente da identidade. O SHA-256 do executor do replay foi
`c282bbb4fd542ed7de89ad8a88570e4bbaf6032acbc06829f844c22568e43b7c`.
Foram 41,13 s com cache, incluindo geração do player em 5,78 s, compilação
do replay em 3,87 s e do player em 4,65 s. O teste de sintaxe de
`--revision` com `46aa340e10cf` passou. A revisão histórica não foi ligada
nem executada.

Em `--factory`, o Original forneceu 1.056.001 amostras em 22 s sem comandos
de entrada. O SHA-256 do mono foi
`05592ca94824d6559828de8383e7cd6945afa381efce1cf8e472ee7bea54598c`.
O autoteste de 1.200 quadros preserva os três SHA-256 anteriores. Só nesse
teste, `--transfer-hash` acompanha em separado o PCM por transferência.
A chave adicional `mk3/self-check/speaker` cobre a saída por quadro do player.
Nos 300 quadros iniciais silenciosos o dispositivo recebeu e completou
263.220 amostras por edição, sem esvaziamento da fila. Em `--device` com
som ativo, a edição Original entregou e completou 1.395.073 amostras sem
esvaziamento em 29,59 s. A comparação dos pares termina antes do dispositivo
em 29 s de emulação. As 3.072 amostras de cauda ficam fora da referência.
Não houve gravação da saída física.

Na versão 11 dos slots, a fila, os eventos de desligamento e o relógio
acompanham a fase do reamostrador. Em `--states`, cada edição reproduziu
os 109 quadros de 1481 a 1589 após carregar da memória e do arquivo, inclusive
PCM e imagem. O estado final coincidiu na repetição em memória. A restauração
também passou em torno do reinício do DAC, dos quadros 152 a 194.
Slots v10 reais de ambas as edições gravados pelo player anterior no quadro 180
carregaram e foram salvos em v11 no quadro 186. Na migração, a fase anterior é
mantida e a fila começa vazia, pois o player antigo já tocou as transferências.
Uma retomada v10 não refaz o histórico de áudio anterior ao slot.

No MK1, dois diretórios da U3 contêm 69 e 54 ponteiros para 69 registros.
São 677 bytes estruturais, com ganho líquido de 549 bytes após sobreposições.
Restam 43.767 bytes de função desconhecida na U3.
O teste de serviço confere a retomada de FILL e os destinos de EXGPC
além do estado final. Na busca estática, `possible_returns_after_exgpc` marca
endereços salvos que podem ser usados como retorno. A instrução troca o PC
com um registrador. É preciso observar o destino antes de ampliar o gerador.
Na nova comparação do MK1 com o Original, os 34 registros e o relógio
coincidiram no serviço em `ffc7e260` (10.942.836 ciclos) e na rota normal
em `ffc8d4b0` (18.851.178 ciclos). A terceira fatia de serviço chegou a
`ffc7e270` no ciclo 13.665.288. A quarta atingiu o limite de interrupções
de vídeo em `ffc7e0d0`, ciclo 14.053.532, com 1.571.334 instruções do laço.
Também nesses dois pontos coincidiram os registros, o relógio e a contagem
de 254 gravações. Os 16 EXGPC levaram aos mesmos sete destinos no Original.
Esses pontos não comprovam o áudio da U3.

### Comparação ampliada e custo da verificação

No Windows, com o mesmo Original e os mesmos chips do levantamento acima,
as duas rotas do MK2 passaram em 320, 600, 1.200, 1.800 e 2.400 quadros.
Em outra sequência, com controles de movimento, defesa e golpes a partir
do quadro 520, passaram em 2.400 e 3.200 quadros. O último ponto tem 18
rasters intermediários e o final, CPU34, oito arquivos da placa, 12 do
DSP/DCS e, por rota, 1.828.126 amostras do DAC e 2.808.001 tanto de mono
float32 como de PCM16. Ciclos finais 365.625.003 e 365.625.014.

`python tools/oracle/test_mk2_dcs.py --original` repetiu a comparação integral
em 55,49 s. `--extended` comparou os hashes dos dois replays nativos com os
da referência em 15,32 s. As duas receitas de 142 quadros continuaram iguais
com `--optimized` em 6,77 s. As compilações de diagnóstico com os objetos
de `fast` e a janela Unicode no mesmo cache levaram 27,16 s na primeira
compilação da janela e 4,24 s com os 27 objetos disponíveis. Medição local,
sem garantia de tempo a frio. O perfil de publicação não mudou.

No MK3, `python tools/oracle/verify_dcs.py --history` comparou 1.728.001
pares em 36 s do Original. O player limpou 1.049.280 amostras do registro
do DAC e acumulou mais 74.640 até o quadro 1.975.

No MK1, `python tools/oracle/verify_u3.py` levou 21,68 s para quatro rotas
em paralelo. O TMS do Original forneceu comandos com o ciclo de escrita
à placa de áudio nativa. Nos nove primeiros segundos por rota, coincidiram
ciclo do 6809, PC, endereço, valor e banco de 1.945.187 escritas de periféricos,
sendo 299.904 no DAC. As rotas foram fábrica, jogo, jogo com direita e
jogo com baixo. A sonda ampliada exige um evento de cada lado após o limite.
Ficam abertas a emissão dos comandos pelo TMS nativo nessas rotas e a
comparação integral do PCM do MK1.

### Busca incremental e ensaio dos geradores

Para iterar durante o desenvolvimento, use na raiz do projeto

```powershell
$r = python tools/oracle/rom_sweep.py all --observations reuse --gaps | ConvertFrom-Json
if ($LASTEXITCODE) { throw 'Lote incompleto' }
$r.reused_observations
$f = $r.games.mk2.main.frontier
$f.observed
$f.outside_routes.trials | Where-Object {
    $_.trial.status -eq 'batch' -and !$_.also_read -and !$_.overlaps_data -and
    !$_.possible_returns_after_exgpc -and !$_.possible_inline_after_call -and !$_.missing_successors
} | Select-Object -First 5 pc, family, predecessors
```

Sem a opção, a coleta é nova e não grava resumos. `refresh` refaz a coleta e
substitui os resumos das rotas pedidas. `reuse` coleta as que faltarem ou
mudarem. Os 18 arquivos locais `generated/<jogo>/<sha>/sweep-v1-<rota>.zlib`
somam 1.218.054 bytes. Cada um contém conjuntos de endereços, variantes de
áudio, máscaras de leitura e limites de registros. Há uma única duração por
rota. A chave inclui chips autenticados com mapeamento, Original, CMOS,
rota, duração e fontes da instrumentação Python e Lua. O gravador compara a
releitura em memória com a observação inteira antes da troca atômica.
A leitura verifica a integridade do resumo. Use apenas resumos locais de
confiança. A análise dos geradores, da instalação e das lacunas roda de
novo. Para confirmar mudanças de comportamento, colete novamente no
Original e execute a comparação diferencial da rota.

O campo `outside_routes` examina uma aresta a partir de cada PC emitido que
a busca iniciada nas rotas não alcançou. Conta destinos únicos sem corpo,
separa DW e EMU e ensaia a emissão em memória dos demais. No MK1 testa
as três partições isoladamente. No MK2 usa as formas do emissor em lote.
Um ensaio bem-sucedido ainda exige demonstrar o destino e a partição,
verificar os sucessores, compilar e comparar com o Original. A lista de
sucessores ausentes só cobre os alvos estáticos conhecidos. Nenhum ensaio
altera tabelas, instalação, proteções ou contagem de código executado.

| Jogo | Destinos extras | DW / EMU | Ensaios | Emissão possível | Com sucessor ausente entre os emitidos |
|---|---:|---:|---:|---:|---:|
| MK1 | 29 | 7 / 0 | 22 | 20 | 18 |
| MK2 | 4.240 | 3.931 / 30 | 279 | 167 | 107 |
| MK3 | 12.320 | 12.222 / 98 | 0 | 0 | 0 |

Medições locais no Windows, seis rotas por jogo, quatro segundos por rota.
Antes da ampliação, 48,364 s com coleta nova. Com a triagem ampliada,
50,475 s com coleta nova e gravação dos resumos, 7,422 s na reanálise
das mesmas 18 rotas (6,8 vezes). Coleta e leitura levaram respectivamente
43,725 e 0,575 s. Os SHA-256 do JSON de cada jogo com chaves ordenadas e
sem `analysis_seconds` coincidiram. Permanecem os 9/5/7 alvos estáticos
da busca iniciada nas rotas e os 1.859.000 bytes desconhecidos.

O decodificador aceita PCs em bits dispersos pela entrada padrão com
`--pcs`. O teste selecionou 64 posições por jogo a partir de FF800000h
com passo 20000h, executando os jogos em paralelo. O número de processos
por jogo caiu de 64 para 1 e o de linhas de 32.768 para 64. A compilação
do decodificador levou 2,06 s à parte. Com o executável pronto, MK1/MK2/MK3
levaram 2,547/2,517/2,528 s antes e 0,070/0,072/0,059 s na rodada final.
Com cache explícito, `decode` preserva a leitura sequencial antecipada.
O teste de checksum do MK2 usa a sequência completa, com 644 instruções
executadas em 1.449 ciclos. Sem cache explícito decodifica apenas os PCs pedidos.
O MK1 usa a união das partições para a geração normal. Gerar e conferir
o texto dos três grafos passou de 1,31 para 0,68 s. O inventário integral
continua decodificando todas as posições alinhadas dos três jogos.
`all --check-generation` conferiu 15/40/19 arquivos byte a byte em 6,55 s.

No MK2, com a geração pronta, a consulta de dependências passou de 11,57
para 3,45 s em lotes paralelos de duas unidades, com os mesmos 142 arquivos
e hashes agregados. O replay confere as fontes antes e depois. A repetição
de `--original` com as duas rotas de 3.200 quadros passou em 47,16 s.
No MK1 a sonda U3 ampliada levou
30,50 s. Coincidiram 99.483 leituras e 1.945.187 escritas em ordem, incluindo
a direção de cada transferência. No MK3 a compilação simultânea à captura
atingiu o limite de 30 s. O player compilado separadamente passou em dez
quadros e a prova `--history` com objetos disponíveis levou 37,82 s.
Após o primeiro descarte na amostra de saída 1.617.932, coincidiram mais
110.069 pares float32 e PCM16, dos quais 110.019 tinham PCM16 não nulo.

### Prova dos 187 candidatos no Original

O verificador regenera o lote de 31/12/2026 em memória e confere o
SHA-256 dos PCs e predecessores por revisão em `verify_candidates.py`.
Os endereços do TMS34010 são em bits.
Os 20 candidatos do MK1 e os 167 do MK2 vieram dos ensaios de emissão
fora das rotas. Não havia candidato do MK3 no lote. O verificador refaz
as arestas dos predecessores a partir da ROM e confere o código instalado.

Cada comando abaixo faz nova coleta, em processos do Original com
diretórios separados. Execute um por vez na raiz, com os jogos fechados.

```powershell
python tools/oracle/verify_candidates.py all --seconds 10 --cabinet blank --cabinet factory --cabinet service
python tools/oracle/verify_candidates.py all --seconds 16 --cabinet play --cabinet play-right --cabinet play-down
python tools/oracle/verify_candidates.py all --seconds 28 --cabinet play-right --cabinet play-down
python tools/oracle/verify_candidates.py all --seconds 32 --cabinet play --check-reads
python tools/oracle/verify_candidates.py mk1 --service-scan --seconds 13
python tools/oracle/verify_candidates.py mk2 --service-scan --seconds 14 --check-reads
python tools/oracle/verify_candidates.py mk3 --service-scan --seconds 14
python tools/oracle/verify_candidates.py mk3 --native --seconds 30 --cabinet factory --cabinet play
```

O modo de serviço usa a chave da placa e de zero a sete pulsos de direção
para baixo, a partir do quadro 220. Aplica soco alto no 330 e início no 360.
Confere as transições nas portas. Não presume que cada seleção abra
um menu diferente. Nenhuma receita força registradores, PC ou RAM.

| Jogo | Candidatos | Executados | Leitura de dados sem execução | Sem testemunho no lote |
|---|---:|---:|---:|---:|
| MK1 | 20 | 0 | 1 | 19 |
| MK2 | 167 | 0 | 19 | 148 |

Por rota, consulte `first_frame`, `data_readers`, `predecessors` e `missing`.
O resumo de cada comando separa `targets_fetched`, `targets_read_without_fetch`
e `targets_unseen`. Para juntar rodadas, faça a união de cada conjunto de
execuções e leituras antes de contar. O MK2 leu 18 alvos no serviço e dois
na partida, um deles em ambos. Nenhum fetch observado ficou sem corpo.
As observações finitas não descartam execução futura nem garantem o sucesso
de uma instrução com proteção condicional.

No MK1, o Original executou o EXGPC em FFCA75C0. A palavra seguinte,
FFCA75D0, apareceu como dado do leitor FFC8A7D0. No MK2, FFA67220 e
FFA67250 foram lidos por FFA59180. A sonda registra o endereço efetivo
do operando antes do incremento. O decodificador confere a forma do
leitor. MOVB consome oito bits e MOVE usa o campo 0 ou 1 de ST. Só entram
bytes inteiros dentro do operando e da palavra observada, com o valor da
palavra conferido na região carregada. O inventário registra sobreposições.

`tms_candidate_reads.json` contém a prova inicial dos seis leitores em bits
[início, fim), inclusive leituras fora dos candidatos. O comando com
`--check-reads` compara os intervalos e hashes por rota com a prova da
revisão correspondente. Há provas de dados para MK1 e MK2 na partida de
32 s e MK2 nas oito seleções de 14 s. A identidade inclui script efetivo,
CMOS, configuração e mapeamento. Na mesma busca de seis rotas de 4 s, a
contagem física de bytes desconhecidos caiu de 1.859.000 para 1.858.502
de 49.020.928. A redução foi de 20 bytes no MK1 e 478 no MK2. O MK3
permaneceu com 834.292. Nenhum PC novo foi admitido no produto.

#### Saltos por registrador do MK3

O modo `--details` lista as arestas de CALL, JUMP e EXGPC em que o destino
do registrador coincidiu com a próxima busca na ROM. A contagem
`unmatched` preserva pares diferentes sem inferir a causa. Na partida
de 32 s foram um no MK1 e onze no MK2. As seleções de serviço do MK3
mostraram 180 pares distintos em 73 locais do Original. A existência de
corpos para os destinos não prova a execução nativa dessas oito rotas.

No MK3, `--native` compara a sequência completa de ciclos, origens e
próximos PCs observados nos locais monitorados, inclusive repetições e
eventuais desvios. A fronteira é a primeira busca elegível após o aviso
de quadro a partir do segundo 29, com ST.P limpo. Confere ciclo, PC,
ST e 31 registradores contra o replay nativo nesse ponto. É possível
passar um segundo sem um novo salto. A fronteira independe da frequência
dos saltos. As duas rotas levaram 38,59 s no Windows e coincidiram.

| Rota | Eventos de entrada | Ciclo exclusivo | Transferências | SHA-256 da sequência |
|---|---:|---:|---:|---|
| factory | 0 | 181.307.330 | 662 | `aee92d016a356d65468d7dea141fa4e31f66023799525525c8d1c0763aa994ff` |
| play | 38 | 181.307.326 | 710 | `d8594c7f7f954a7d0082cced9713d9bb40f81f2529e545194e7b96e0cfdc111c` |

Essas provas cobrem os saltos monitorados em ROM e o estado TMS no
ponto comparado. Permanecem abertas as demais combinações de entradas,
execução em RAM, temporização dos demais dispositivos e equivalência
global. Os hashes identificam a comparação feita. Para revalidar, rode
novamente as sondas integrais.

### Interrupções entre o salto e a próxima busca

No Original de SHA-256 `84b690dad588253139ea49ae5e3c9fcddf9df7bcd526fccd1724ec7e09120dec`,
a partida de 32 s reproduziu as 12 diferenças de `unmatched`. As 12
foram interrupções. O modo `--irq` mantém o contador original. Exige
as duas leituras do vetor, o destino do vetor na ROM autenticada, PC e ST
na pilha, SP, ST de entrada, RETI e a primeira busca após a restauração.
O endereço de retorno de CALL também precisa estar na pilha. A sonda
confere 3 ciclos de CALL ou 2 de JUMP, 16 de entrada e 11 de RETI.
Um evento sem retorno ou com evidência incompleta reprova a coleta.

| Jogo | Origem em bits | IRQ | Casos | Entrada | RETI |
|---|---|---|---:|---|---|
| MK1 | FFCE43F0 | DI | 1 | FFC98BD0 | FFC99900 |
| MK2 | FF80DE00 | INT1 | 9 | FF8045D0 | FF8046D0 |
| MK2 | FF9F92D0 | INT1 | 1 | FF8045D0 | FF8046D0 |
| MK2 | FF9FA400 | INT1 | 1 | FF8045D0 | FF8046D0 |

Os hashes dos registros de entrada e retorno foram
`197f4bf26b6f9ca6dca1a6ca4168baeab6970f6e851994c7a129b897898d6b5f`
no MK1 e `e16ac4af3ece91b7a5def17de8418a58d65409867343bbf02b876b530112ec8c`
no MK2. Essa análise compara a previsão do registrador com a execução
no próprio Original. A entrada do tratador não vira destino do salto.

### Novas rotas para os 167 alvos sem observação

Execute na raiz, em sequência, com os jogos fechados.

```powershell
python tools/oracle/verify_candidates.py all --seconds 32 --cabinet play --irq
python tools/oracle/verify_candidates.py mk1 --seconds 28 --cabinet duel --cabinet cross --irq --check-reads
python tools/oracle/verify_candidates.py mk2 --seconds 28 --cabinet duel --cabinet cross --irq --check-reads
python tools/oracle/verify_candidates.py all --seconds 32 --cabinet late-duel --irq --all-readers --check-reads
python tools/oracle/verify_candidates.py mk3 --seconds 32 --cabinet duel --cabinet cross --cabinet late-duel --native --irq
python tools/oracle/test_mk2_dcs.py --duels --original
python tools/oracle/test_mk2_dcs.py --duels
python tools/oracle/rom_sweep.py all --seconds 4
```

As entradas usam CMOS de fábrica, fichas, início dos dois jogadores,
direções distintas, socos e chutes. A leitura da porta ativa em nível
baixo confere cada pressão e soltura. Em `late-duel`, a primeira ficha
é pedida no quadro 1228. O roteiro descreve os pedidos de controle.
Ele não determina qual tela o jogo deve exibir.

A sonda observa os 187 PCs. `initially_unseen` separa o conjunto original
de 19 + 148 por interseção com as leituras do primeiro lote e SHA-256.
O campo `bus_only` indica palavra lida sem confirmação do byte usado.
`consumed` exige ao menos um byte inteiro do operando na palavra.
As duas rotas de 28 s juntas mostraram 268 pares de origem e destino
no MK1 e 282 no MK2. A conferência dos intervalos e hashes levou
34,06 s com as quatro capturas em paralelo.
Nas três rotas adicionais nenhum dos 167 teve busca de instrução.
No MK1, em `late-duel`, o Original executou o predecessor FFDCBE20 e
o leitor FFDF9B40 consumiu o intervalo [FFDCBE30, FFDCBED0) em bits.
São 20 bytes lidos por MMFM, com o ponteiro de cada leitura de 32 bits
observado antes do incremento. Ficam 18 endereços no MK1 e 148 no MK2
sem execução ou leitura testemunhada. Nenhum corpo novo foi emitido.

Na coleta ampliada, `--all-readers` cobre apenas as formas reconhecidas
por `reader_form`. No arquivo de fatos, os intervalos dessas rotas
são a união dos bytes inteiros conferidos. O hash da rota vincula cada
intervalo ao seu leitor antes da união. Outro hash confere a tabela de
PCs e formas de operandos admitidos. A mesma busca de seis rotas de 4 s
passou de 1.858.502 para 1.851.232 bytes desconhecidos em 49.020.928.

| Jogo | Leitores com evidência em late-duel | Bytes distintos lidos | Bytes desconhecidos no inventário |
|---|---:|---:|---:|
| MK1 | 77 | 6.141 | 165.593 |
| MK2 | 85 | 4.521 | 856.017 |
| MK3 | 82 | 6.424 | 829.622 |

O replay do MK2 aplicou 84 transições por rota nos primeiros 500
quadros de `duel` e `cross`, com horizonte de 57.125.000 ciclos.
Coincidiram CPU34, memórias e vídeo da placa, rasters dos quadros
120, 180, 260, 400, 495 e final, DAC, áudio do alto-falante, PCM16 e
estado terminal DSP/DCS. A comparação direta com o Original levou
23,51 s e a verificação nativa dos hashes 9,56 s em paralelo no Windows.

O replay do MK3 conferiu cada transferência indireta até o ponto
indicado, incluindo duas entradas de INT1 na rota tardia. Ciclo, PC,
ST e 31 registradores coincidiram nos três pontos de controle.

| Rota | Transições | Ciclo exclusivo | Transferências |
|---|---:|---:|---:|
| duel | 172 | 193.760.066 | 1.045 |
| cross | 172 | 193.760.066 | 1.045 |
| late-duel | 82 | 193.760.068 | 2.112 |

As três comparações do MK3 levaram 44,82 s. A coleta tardia de dados
dos três jogos levou 34,82 s na revalidação. As medições incluem
preparação e captura. Neste lote não houve medição de geração a frio.
Continuam em aberto as rotas sem testemunho, as proteções condicionais,
a execução em RAM e a equivalência de dispositivos fora dessas janelas.

### Serviço e partida com dois jogadores no lote de 166

O lote começou com 18 endereços no MK1 e 148 no MK2. O MK3 não
tinha candidatos nessa lista. O campo `cohort_166` mantém a base
anterior a estas rotas. O denominador conta endereços de instrução
candidatos e não bytes ou porcentagem de execução nativa.

| Jogo | Candidatos | Execução comprovada | Dados sem execução observada | Pendentes |
|---|---:|---:|---:|---:|
| MK1 | 18 | 1 | 0 | 17 |
| MK2 | 148 | 0 | 70 | 78 |
| Total | 166 | 1 | 70 | 95 |

Na raiz, com os três jogos fechados, execute cada comando em separado.
As sondas do Original usam o mesmo executável identificado acima.
O CMOS e os ajustes de teste ficam em diretórios temporários individuais.

```powershell
python tools/oracle/verify_candidates.py mk2 --seconds 17 --cabinet pricing --cabinet custom --cabinet streak --cabinet difficulty --irq --all-readers --check-reads
python tools/oracle/verify_candidates.py mk2 --seconds 12 --cabinet switches --cabinet sound-test --cabinet audits --cabinet utilities --irq --all-readers --check-reads
python tools/oracle/verify_candidates.py all --seconds 26 --cabinet versus --irq --all-readers --check-reads
python tools/oracle/verify_candidates.py mk1 --seconds 11 --cabinet switches --cabinet sound-test --cabinet custom --cabinet difficulty --irq --all-readers
python tools/oracle/mk1_service.py
python tools/oracle/test_mk2_dcs.py --duels --original
python tools/oracle/test_mk2_dcs.py --duels
python tools/oracle/verify_candidates.py mk3 --seconds 26 --cabinet versus --irq --all-readers --native
python tools/oracle/rom_sweep.py all --check-generation
python tools/oracle/rom_sweep.py all --seconds 4
```

As rotas enviam pulsos de direção e soco alto pelos campos da placa.
No MK2, as quatro seleções de ajustes de 17 s demonstraram consumo de
bytes em 61 palavras candidatas. As quatro de 12 s acrescentaram nove,
sem sobreposição. Nenhum dos 70 endereços teve busca de instrução.
As leituras têm intervalos e hashes por conjunto em
`tools/oracle/tms_candidate_reads.json`. Os limites estáticos de tabelas
por si sós não contam como observação. Uma tentativa de sondagem de
36 s excedeu o limite por processo e não entrou na prova.

#### Laço principal do MK1

No quadro 375 de `difficulty` houve busca em FFE354A0. As quatro rotas
de serviço da comparação alcançaram 847 PCs antes sem corpo. Outros 92
estavam no grafo de inicialização e precisavam estar também no laço
principal. A partição `service` de `tools/mk1/partitions.json` contém os
939 endereços em bits. O gerador decodifica esses locais na imagem
autenticada da revisão 5.0 e emite 28.363 PCs no laço principal.
O SHA-256 do grafo é
`dc7ec0f2f102a0eeb66ec510499e48567fab7629e7132fbc18e5cac645c54f4c`.

O ensaio inicial parou em FFE20150 por falta de entrada no laço
principal. Após incluir as entradas reaproveitadas, as chamadas em
FFE13C10 e FFE2A930 encontraram a barreira de tempo dos blocos atômicos.
Com a chave de teste ativa, o gerador usa instruções individuais com
verificação de IRQ a cada fronteira. A partida mantém a proteção dos
blocos atômicos. A comparação da retomada de FILL em FFE20210 detectou
14 ciclos de diferença com o relógio de áudio do gabinete. A sonda de
reset usa `UseReferenceScheduler` como o comparador de inicialização.

`mk1_service.py` compila em pasta temporária a geração local com um
observador no executor. Inicia o Original e o nativo com o mesmo CMOS
e DSW FE7C, verifica a porta IN0 completa e reproduz a fita desde o
reset. Compara em ordem o ciclo, PC, ST e os 31 registradores na primeira
execução de cada PC novo para o laço, na busca seguinte e nas retomadas
de operações gráficas com ST.P ativo. A união precisa corresponder à
partição inteira e cada execução alcança pelo menos 68.750.000 ciclos.

| Rota | Transições | PCs da partição | Pontos comparados |
|---|---:|---:|---:|
| switches | 6 | 310 | 421 |
| sound-test | 38 | 32 | 36 |
| custom | 38 | 423 | 499 |
| difficulty | 30 | 588 | 690 |

Os 1.646 pontos coincidiram. A última rodada no Windows levou 25,81 s,
com 16,16 s até a captura e 2,88 s de compilação com cache. As rotas
compartilham PCs. Esta prova não compara toda a RAM, todos os quadros,
o barramento ou o áudio do MK1. Para reproduzir as provas históricas,
`--check-reads` recupera a instrumentação de leitura anterior à expansão
quando a receita registrada a exige. A verificação dos corpos disponíveis
continua usando a geração atual.

#### Placa e DCS

`versus` adia as fichas para os quadros 108 a 172 e pede o segundo
início nos quadros 210 e 226. No MK1 foi possível observar os dois
jogadores na seleção. No MK2, os 640 quadros iniciais tiveram 70
transições e horizonte de 73.125.000 ciclos. Coincidiram CPU34, memórias,
vídeo da placa, rasters 180, 272, 420, 520, 620 e final, DAC, alto-falante,
PCM16 e estado terminal DSP/DCS. No MK3, a fita de 210 transições
reproduziu 1.046 transferências indiretas e o estado TMS no ciclo
156.287.607. A comparação do MK3 levou 38,84 s.

#### Inventário

A geração em memória coincidiu integralmente com 15 arquivos do MK1,
40 do MK2 e 19 do MK3. A geração levou 1,12 s, 6,51 s e 4,98 s,
respectivamente, com decodificador disponível. Não houve medição a frio.
A varredura de seis rotas de 4 s levou 52,38 s. Os bytes de função
desconhecida caíram de 1.851.232 para 1.841.400 de 49.020.928.
Restam 161.627 no MK1, 850.188 no MK2 e 829.585 no MK3.
No MK2, outros 3.138 bytes com evidência de código passaram a ter
também evidência de dados. O inventário mantém essas sobreposições.

### Diagnósticos e seleção no lote de 95

`cohort_95` em `tools/oracle/verify_candidates.py` fixa por SHA-256 os
17 alvos do MK1 e os 78 do MK2 após o lote anterior. As duas partidas
variam as direções na seleção e alternam os comandos dos dois jogadores.
Nos 26 s de cada uma, nenhum dos 95 teve busca ou consumo observado.
O MK1 percorreu 7.364 e 7.315 PCs distintos, o MK2 percorreu 8.020 e
7.120. Todos tinham corpo. Essa observação não verifica a execução
nativa das partidas nesses dois jogos.

No MK2, três opções do diagnóstico de serviço, com o ajuste de teste
ativo desde o reset e confirmação por soco alto, reduziram a lista
para **87 candidatos**. Os 17 do MK1 permanecem abertos. Dos 70 do MK2,
22 estão em FF85 e 12 em FFA7. Os limites estáticos das tabelas
continuam insuficientes para classificá-los.

| Rota | Primeiros bits de palavras consumidas no MK2 | Bytes |
|---|---|---:|
| `diag-0` | FFA670E0 | 2 |
| `diag-2` | FFA6FEC0, FFA70090, FFA70290, FFA702B0, FFA702D0, FFA702F0, FFA70CC0 | 14 |

As duas metades de cada palavra foram lidas, sem busca de instrução
observada. O intervalo em bits vai do endereço indicado até ele mais
16, com fim exclusivo. Aos 11 s somente a primeira palavra apareceu.
A prova de 14 s em `tms_candidate_reads.json` inclui os 142 intervalos
da união dos leitores, com hashes por rota e identidade do Original
`84b690dad588253139ea49ae5e3c9fcddf9df7bcd526fccd1724ec7e09120dec`.

#### Execução nativa desde o reset

No MK1 revisão 5.0, a partição de serviço ganhou 177 entradas no laço
principal, 93 delas já presentes no boot. O gerador local emitiu
28.540 PCs no laço. O grafo tem SHA-256
`2f623832cd871f39a02db28ba316a21775af9728f2ae005ffe277c5c86fd7b4e`.
O teste de memória usa A15 como endereço de controle com IE desativado.
Os acessos à pilha continuam exigindo RAM. As próximas paradas ocorreram
na escrita de byte no watchdog e nos campos desalinhados da paleta e
da VRAM. O TMS34010 combina as palavras vizinhas antes da escrita.
A palavra além de cada banco lê todos os bits altos e não armazena dados.

As nove rotas de 11 s do MK1 cobriram os 1.116 PCs de serviço em 2.373
comparações de ciclo, PC, ST e 31 registradores. Em `diag-2` e `diag-5`
coincidiram também 52 e 48 escritas em ordem, com PC de origem,
endereço e valor. A sonda cobre o final da paleta, os acessos logo
após os dois bancos e a escrita no watchdog em FFE26C00. Separadamente
foram iguais as oito escritas de cada rota na última palavra mapeada
da VRAM durante os campos desalinhados em FFE26BE0. A comparação não
mede expiração do watchdog nem o quadro de vídeo completo. A captura
levou 15,95 s, a compilação com cache 9,54 s e a prova completa 32,71 s.

No MK2 L3.1, a primeira parada do diagnóstico de som foi FFA339F0.
O decodificador omite o sufixo de byte em MOVB_AR. O emissor valida
o destino contra o opcode e usa a leitura de byte com extensão de sinal
e custo de cinco ciclos. O grafo passou de 64.017 a 64.036 PCs.
Um corpo substituiu a parada e 19 entradas vieram do fechamento estático.
O SHA-256 do grafo é
`0a977b1117a57b8186873e547427a05ea06bf0a9d483777f1ec6a0e004ecf003`.
A rota `diag-3` executou 14 dos 20 corpos em 11 s. O comparador
confirmou os 18 pontos de CPU, com 12 transições de entrada.

O primeiro replay usou a hora da leitura de IN0 como pedido. A placa
aplica o pedido no quadro seguinte. A sonda passou a registrar o instante
da chamada no Original em ticks de 100 MHz e a conferir a leitura do
quadro seguinte. A interrupção prematura em PM 010F desapareceu.
No ADSP-2105 foram observadas quatro entradas IRQ2 no laço D5–E1
e retornos em D9, DC, DE e D6. A admissão exige o firmware, a pilha
ativa e os hashes de PC e contador. A comparação direta usa a palavra
PM de 24 bits, PC, dez registradores e os tempos relativos à primeira
entrada. Não verifica a época absoluta do DSP nem toda a memória.
A compilação com cache levou 10,29 s e a execução nativa 2,66 s.

No MK3 revisão 2.1, as duas fitas de 210 transições produziram 1.070
transferências indiretas comparadas por rota até o ciclo 175.023.837,
com estado da CPU igual nessa fronteira. Em `rush` a prova de 29 s
incluiu 1.838 identidades PM conhecidas, 245.907 leituras da ROM,
902.162 leituras de buffer, 902.160 amostras do DAC e 1.392.001
amostras no misturador e na saída PCM16. O teste levou 50,72 s,
incluindo compilações do replay e player de 5,54 s e 5,92 s.

#### Reprodução e inventário

Com os jogos fechados, execute separadamente na raiz no Windows.

```powershell
python tools/oracle/verify_candidates.py all --cabinet mirror --cabinet rush --seconds 26 --irq --all-readers
python tools/oracle/verify_candidates.py mk2 --cabinet diag-0 --cabinet diag-2 --cabinet diag-3 --seconds 14 --irq --all-readers --check-reads
python tools/oracle/mk1_service.py
python tools/oracle/mk2_service.py
python tools/oracle/verify_candidates.py mk3 --cabinet mirror --cabinet rush --seconds 29 --irq --all-readers --native
python tools/oracle/verify_dcs.py --rush
python tools/oracle/rom_sweep.py all --check-generation
python tools/oracle/rom_sweep.py all --seconds 4
```

A regeneração com decodificador disponível levou 1,75 s, 9,63 s e
6,67 s. Os 15, 40 e 19 arquivos coincidiram integralmente. Não houve
medição a frio. Em 50,94 s a varredura encontrou 161.255, 848.893 e
829.585 bytes desconhecidos. São 1.839.733 de 49.020.928, redução
de 1.667 no lote. A contagem inclui evidência de dados fora das oito
palavras e preserva sobreposições entre dados e código.

### Menu interno do MK1

O menu interno nunca tinha sido traduzido. O motor parava em FFDD0D40,
no quadro 858, quando o último toque do código abria o menu na demonstração.
A parte `secret_menu` de `tools/mk1/partitions.json` tem 485 PCs, todos
executados pelo Original. A volta do menu reinicia o jogo a quente e
regrava os registradores 0 a 27. Os de vídeo, do host e de pixel recebem o
valor que já tinham, e CONVSP e CONVDP voltam a zero.
`Mk5IrqController::WriteIo16` aceita isso e ainda recusa valor novo nos
registradores de vídeo, do host e de pixel.

`python tools/oracle/mk1_secret_menu.py` compara 22 rotas com o Original:
CPU e relógio na primeira execução de cada endereço. Memória, vídeo e som não entram
na comparação. A rota `secret-menu` de `tools/mk1/routes.py` abre o menu,
entra em HELLO, de onde o jogo reinicia, e volta à demonstração. Sem a partição, ela para em FFDD0D40.

Na contabilidade, o jogo escreve ERROR ao lado de um contador do CMOS com
soma de verificação inválida, e o motor parava ali, em FFDFFAE0. A rota
`bookkeeping` parte desse caso: o Original grava o contador de moedas, e a
imagem do CMOS é tirada antes da gravação da soma, como numa queda de energia.

O Original não executou estes trechos nas 22 rotas, e eles seguem fora do
laço principal: FFDFCEB0 a FFDFCF50 (erro da placa de som), FFE0ADC0 a
FFE0ADF0 (volta do final),
FFE28250, FFE227B0 a FFE227E0 e FFE22AB0 a FFE22B10. Dos dois últimos, seis PCs
existem só no grafo de boot.

### Custo da geração

Faixas de tempo de duas rodadas com a lógica anterior e três com a atual,
três jogos em paralelo, processos Python novos, decodificador já compilado.
Cada rodada gerou do zero os arquivos de C++ e comparou seu conteúdo integral
com a instalação. A tabela mede geração, sem incluir a comparação ou a
compilação do jogo. O segundo teste da lógica anterior usou os módulos
Python de referência com a interface textual preservada no decodificador.

| Jogo | Antes | Depois | Arquivos iguais |
|---|---:|---:|---:|
| MK1 | 2,66–3,71 s | 1,74–2,31 s | 15 |
| MK2 | 7,64–10,15 s | 4,94–6,38 s | 40 |
| MK3 | 7,79–10,01 s | 3,64–4,88 s | 19 |

O primeiro build do novo decodificador levou 2,17 s. Com ele já disponível,
`all --check-generation` levou 5,50–6,66 s em duas execuções, incluindo
verificação dos chips, geração e comparação. As 524.288 posições alinhadas
por programa coincidiram integralmente entre as interfaces textual e binária.
A captura conjunta também coincidiu com as capturas separadas nos três jogos
em `blank` (1 s) e `play` (4 s). O teste não mediu FPS, compilação completa
dos jogos nem execução nativa diferencial destas seis rotas.

## Próximos jogos

Confirme o driver e a revisão, crie um manifesto por conjunto, verifique todos
os chips e reproduza o mapeamento de regiões do Original antes de decodificar.
O caminho rápido atual aceita a janela TMS34010 de 1 MiB em endereços de bits
a partir de `ff800000`. Outra geometria exige adaptar e testar o carregador e
o decodificador. Registre separadamente CPU de áudio, bancos, dispositivos,
reset, controles e parâmetros da placa. Reutilize semântica somente quando
compatível. Para a próxima CPU, mantenha um decodificador de referência até
comparar todas as posições, inclusive sobreposições e o fim da imagem.
