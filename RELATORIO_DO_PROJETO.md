# Relatório do projeto Audio Toolkit

**Atualizado em 31 de dezembro de 2026**

## 1. Resumo executivo

O Audio Toolkit avançou da fase de contratos e infraestrutura para uma
**primeira fatia nativa de processamento de áudio que pode ser compilada,
executada e verificada**. O fluxo demonstrável é:

```text
WAV de entrada → decoder → AudioBuffer Float32 → pipeline → Gain → encoder → WAV
```

Também foi implementada uma entrada independente por microfone. Ela enumera
dispositivos, captura do padrão ou de um dispositivo selecionado e entrega
blocos Float32 próprios ao chamador. O projeto tem um registro explícito do
efeito Gain, testes sem dependência de hardware, um exemplo completo e um
benchmark inicial.

**Situação da milestone 5:** todas as 12 issues de implementação e a issue de
acompanhamento foram fechadas. As entregas foram integradas à `main`; as
branches de trabalho foram removidas. Na última verificação, não havia issues
ou pull requests abertos.

**Qualidade verificada:** 70 casos locais de CTest passaram. Os workflows
nativos e de documentação passaram nos PRs e depois da integração à `main`.
A compilação nativa cobre Linux, Windows e macOS. A captura real também foi
experimentada neste ambiente, sem gravar arquivos de áudio.

**O que isso significa:** existe um núcleo C++20 funcional para demonstrar a
leitura, o processamento por blocos e a escrita de áudio, além da captura
ao vivo. Ainda não existe uma experiência pública para usar o toolkit por
Python, Node.js ou linha de comando, nem uma ABI C estável ou pacote
instalável.

## 2. O que foi construído

### 2.1 Modelo de áudio e buffers

Os metadados descrevem a taxa de amostragem em Hz, a quantidade de canais,
a representação escalar e, quando conhecida, a identidade ordenada dos
canais. Um **frame** é o conjunto de amostras simultâneas: mono tem uma
amostra por frame; estéreo tem duas.

`AudioBuffer` é dono da memória das amostras. As APIs também expõem views
emprestadas, que só são válidas enquanto o buffer dono permanecer vivo e
inalterado. O armazenamento inicial suporta layouts intercalado e planar,
além de Float32, Signed16 e Signed32 para buffers. Operações verificam
dimensões e overflow antes de alocar.

**Por que isso importa:** o formato e a propriedade da memória são parte da
correção do processamento. Saber que um frame tem dois canais não diz, por
si só, se os valores estão intercalados na memória nem qual canal representa
esquerda ou direita; o mapa semântico pode permanecer desconhecido.

### 2.2 I/O e arquivos WAV

O projeto inclui adaptadores miniaudio e operações de leitura e escrita em
blocos:

- A leitura WAV aceita PCM de 8, 16, 24 e 32 bits e IEEE Float32, até oito
  canais, decodificando para Float32 intercalado sem reamostragem.
- A escrita WAV aceita Float32 intercalado, sem mapa de canais explícito, de
  um a oito canais.
- Arquivos podem ser lidos em blocos menores que o arquivo; o último bloco
  pode ser curto. Arquivo vazio é distinto de fonte de duração desconhecida.
- Se houver falha no processamento, a saída parcial não deve ser tratada
  como concluída.

Assim, o fluxo não promete preservar o encoding original. Um WAV PCM pode ser
lido e o resultado salvo como IEEE Float32.

### 2.3 Processor e pipeline

`AudioProcessor` fornece um ciclo de vida explícito: criado, preparado,
processando, drenando e concluído, com estados terminais de falha ou
cancelamento. Antes de processar, valida formato, parâmetros, capacidade,
layout e aliasing.

O pipeline:

1. prepara os processadores e buffers antes de consumir áudio;
2. lê blocos de uma fonte;
3. encaminha cada bloco pelos processadores em ordem;
4. drena processadores no fim da fonte;
5. fecha o destino apenas após sucesso.

O pipeline atual é serial, usa buffers intercalados com formato estável ao
longo da cadeia e não agrega nem preenche blocos curtos. O cancelamento é
observado entre chamadas; não interrompe callbacks no meio.

### 2.4 Efeito Gain e descoberta

`GainProcessor` calcula, para cada amostra:

```text
saída = entrada × linear_gain
```

O parâmetro `linear_gain`:

- é um número finito entre `0` e `16`, inclusive;
- tem valor padrão `1`;
- é definido na preparação e não muda durante o processamento atual;
- é suportado pelo processador em Float32, tanto intercalado quanto planar;
- pode usar processamento in-place exato ou buffers separados.

Gain mantém o formato e a contagem de frames. Não faz clipping nem limita a
saída a `[-1, 1]`; resultados Float32 podem sair desse intervalo. Float32
overflow gera infinito com sinal. Formatos inteiros são rejeitados pelo
processador, sem conversão silenciosa.

O `EffectRegistry` registra explicitamente o Gain, lista descritores em ordem
determinística e valida identificadores e parâmetros antes de criar uma
instância. A descoberta não carrega plugins, examina arquivos nem instancia
efeitos. O registro atual não é um sistema de plugins externos.

### 2.5 Captura de microfone

A API de captura usa miniaudio para enumerar dispositivos e abrir o padrão ou
um índice da lista. A taxa e quantidade de canais vêm do dispositivo aberto.
Os blocos entregues são Float32 intercalados e possuem sua própria memória;
o chamador não precisa manter o buffer temporário do callback.

O callback copia dados para uma fila prealocada e limitada. Se a fila
transborda, a captura termina com `ResourceExhausted` e os dados enfileirados
são descartados, em vez de ocultar uma interrupção no áudio. Desconexão,
interrupção ou erro do dispositivo são terminais. O encerramento acorda
leitores bloqueados e espera o backend parar antes de destruir estado usado
por callbacks.

**Limite importante:** a fila usa mutex; portanto, não há promessa de
garantias hard real-time. Os testes de CI usam backend simulado para verificar
ciclo de vida, desconexão e concorrência sem depender de microfone.

## 3. Demonstrações disponíveis

| Exemplo | O que demonstra |
| --- | --- |
| `metadata_formats` | formatos e metadados |
| `audio_buffer_demo` | criação e uso de buffers |
| `processor_lifecycle` | preparação e ciclo de vida de processador |
| `io_adapter_demo` | adaptação de I/O |
| `read_wav` / `write_wav` | leitura e escrita WAV |
| `pipeline_demo` | pipeline serial |
| `apply_gain` | Gain sobre WAV |
| `effect_discovery` | listagem e criação do efeito registrado |
| `capture_audio` | enumeração e captura de microfone |
| `full_processing_flow` | WAV → Gain → WAV ponta a ponta |

Os guias cobrem [fluxo completo](docs/tutorials/full-processing-flow.md),
[Gain](docs/tutorials/apply-gain.md),
[descoberta de efeitos](docs/tutorials/effect-discovery.md) e
[captura](docs/tutorials/microphone-capture.md), além dos tutoriais de
formatos, buffers, I/O e pipeline. Cada guia explica comandos e resultados.

## 4. Como reproduzir

### 4.1 Compilar exemplos e testes

Com CMake, compilador C++20 e vcpkg instalados, configure `VCPKG_ROOT` para a
raiz da instalação do vcpkg:

```sh
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DAUDIO_TOOLKIT_BUILD_TESTS=ON \
  -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

O manifesto vcpkg declara miniaudio, KissFFT e GoogleTest. KissFFT está no
manifesto, mas ainda não participa do fluxo de Gain descrito neste relatório.

### 4.2 Processar o fixture de referência

```sh
./build/examples/full_processing_flow \
  tests/fixtures/reference_stereo.wav 0.5 /tmp/gained.wav
./build/examples/read_wav /tmp/gained.wav
```

O fixture contém cinco frames estéreo a 48 kHz. O exemplo aplica ganho 0.5,
preserva os metadados de taxa, canais e contagem de frames e gera WAV Float32.
Use caminhos de origem e destino diferentes; o destino é sobrescrito. Em caso
de falha, descarte qualquer saída parcial.

O fixture pode ser regenerado com:

```sh
python3 tests/fixtures/generate_reference.py
```

Os testes completos também criam entradas WAV sintéticas para formatos PCM e
Float32, mono e estéreo. A comparação numérica documentada usa tolerância
absoluta `1e-6`.

### 4.3 Capturar do microfone

```sh
./build/examples/capture_audio
./build/examples/capture_audio 0 512
```

O primeiro comando lista dispositivos e abre o padrão; o segundo seleciona o
índice `0` daquela lista e limita o tamanho de bloco solicitado a 512 frames.
O programa conta dois segundos de frames e não salva a captura.

Neste ambiente, a captura foi verificada a 48 kHz:

- dispositivo padrão estéreo: 96.000 frames;
- G435 selecionado em mono: 96.000 frames.

Disponibilidade e permissões variam por máquina. O smoke test acima não faz
parte dos testes automatizados multiplataforma.

## 5. Testes e integração contínua

Na última execução local foram descobertos e aprovados **70 testes CTest**.
Em grupos, eles cobrem:

- validação e propriedade de `AudioBuffer`;
- lifecycle, parâmetros e aliasing de processadores;
- fila de captura e backend falso, incluindo leitura bloqueada, desconexão e
  encerramento;
- registro determinístico e criação do Gain;
- operações WAV e múltiplas representações de entrada;
- processamento integral, blocos finais curtos, entrada vazia, erros de
  entrada/saída e limpeza após falha;
- a definição única da implementação miniaudio.

A CI nativa executa configure, build e CTest para Linux, Windows e macOS. A
CI de documentação verifica arquivos necessários e links Markdown locais.
Os workflows passaram para as alterações integradas à `main`. A captura
física fica deliberadamente fora da CI para não depender de hardware ou
permissões do runner.

## 6. Benchmark inicial

O benchmark separado pode ser compilado em Release:

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DAUDIO_TOOLKIT_BUILD_BENCHMARKS=ON
cmake --build build-bench --config Release --parallel
./build-bench/benchmarks/audio_toolkit_benchmarks
```

O programa mede Gain in-place e com buffers distintos, alocação/zeragem de
buffers, setup vazio e fluxo em memória para mono/estéreo e blocos de 256,
1.024 e 4.096 frames. Também registra pico RSS do processo inteiro, que não é
memória atribuível a um único buffer.

Baseline exploratório registrado em [`benchmarks/BASELINE.md`](benchmarks/BASELINE.md):
AMD Ryzen 7 5700X, Linux x86_64, GCC 15.2, CMake Release. Alguns valores da
execução registrada:

| Canais | Frames/bloco | Gain separado | Gain in-place | Pipeline |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 256 | 0,277 µs/bloco | 0,262 µs/bloco | 0,314 µs/bloco |
| 1 | 1.024 | 0,949 µs/bloco | 0,976 µs/bloco | 1,089 µs/bloco |
| 2 | 1.024 | 2,130 µs/bloco | 1,960 µs/bloco | 2,159 µs/bloco |
| 2 | 4.096 | 7,942 µs/bloco | 10,194 µs/bloco | 8,276 µs/bloco |

O pico RSS foi 31.485.952 bytes no processo todo. Essa medição única apresenta
variação; não é objetivo de desempenho, limite de tempo real ou comparação
controlada entre máquinas. O próprio documento do baseline explica o que cada
coluna inclui e suas limitações.

## 7. Entregas da milestone

| Issue | Entrega |
| --- | --- |
| #25 | metadados e descritores de formato |
| #26 | `AudioBuffer` e propriedade de memória |
| #29 | integração miniaudio |
| #30 | decoder WAV |
| #31 | encoder WAV |
| #32 | captura de microfone, fila limitada e backend simulado |
| #33 | interface e lifecycle do processador |
| #34 | pipeline serial |
| #35 | efeito Gain |
| #36 | registry de efeitos embutidos |
| #37 | testes do fluxo WAV → Gain → WAV |
| #38 | benchmark e baseline |
| #39 | checklist e resumo de encerramento da milestone |

Os PRs mais recentes desta sequência foram #51 (captura), #52 (integração),
#53 (benchmark), #54 (testes fake da captura) e #55 (resumo da milestone).
Todos foram integrados à `main` e passaram pelos checks configurados.

## 8. Limites e próximos passos possíveis

O trabalho entregue estabelece uma fundação e não deve ser confundido com um
produto de áudio completo. Permanecem fora do escopo atual:

1. **Interfaces públicas:** definir e implementar uma ABI C versionada antes
   de bindings Python/Node.js ou outros runtimes.
2. **Aplicação de usuário:** CLI, TUI, GUI, instalação e distribuição.
3. **DSP adicional:** clipping/limiting explícito, filtros e novos efeitos.
4. **Política de áudio:** conversão e reamostragem, estratégia para mapas de
   canais desconhecidos e gravação da captura ao vivo.
5. **Tempo real:** avaliar se a fila com mutex serve aos casos previstos ou
   requer outro contrato e implementação.
6. **Performance:** repetir baseline com controle de ambiente e ferramentas
   apropriadas antes de tomar decisões de otimização.

Esses itens são possibilidades; nenhum deles foi assumido como trabalho já
iniciado ou como requisito aprovado nesta milestone.

## 9. Documentação de referência

- [README do repositório](README.md)
- [Resumo da milestone 5](docs/milestone-5-summary.md)
- [Roadmap](ROADMAP.md)
- [Tutoriais de fluxo completo](docs/tutorials/full-processing-flow.md),
  [Gain](docs/tutorials/apply-gain.md) e
  [captura](docs/tutorials/microphone-capture.md)
- [Contrato de buffers](docs/audio-buffer-contract.md)
- [Contrato de formatos](docs/audio-format-contract.md)
- [Contrato de processador](docs/processor-contract.md)
- [Contrato de pipeline](docs/processing-pipeline-contract.md)
- [Contrato de descoberta de efeitos](docs/effect-discovery-contract.md)
- [Baseline de benchmark](benchmarks/BASELINE.md)
