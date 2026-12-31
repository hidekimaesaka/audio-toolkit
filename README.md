# Audio Toolkit

**Um núcleo nativo de áudio em C++20, com leitura e escrita WAV, captura de
microfone e um fluxo completo de processamento com Gain.**

> **Status — primeira fatia de processamento entregue.** O projeto já contém
> código funcional, exemplos executáveis, testes automatizados e benchmarks
> iniciais. A API C++ ainda é interna: não há ABI pública estável, bindings,
> CLI, TUI, GUI ou pacote instalável.

[Relatório completo do projeto](RELATORIO_DO_PROJETO.md) ·
[Resumo da milestone 5](docs/milestone-5-summary.md) ·
[Roadmap](ROADMAP.md) ·
[Tutoriais e exemplos](docs/tutorials/full-processing-flow.md) ·
[Contribuição](CONTRIBUTING.md) · [Licença](LICENSE)

## O que já funciona

- Metadados explícitos para taxa de amostragem, canais e representação das
  amostras; buffers próprios intercalados ou planares.
- Adaptador de I/O baseado em miniaudio e leitura/escrita WAV em blocos.
- Pipeline serial que conecta uma fonte, processadores e um destino.
- `GainProcessor`: multiplica cada amostra Float32 por um ganho linear finito
  entre 0 e 16.
- Registro imutável para descobrir e criar o efeito embutido `gain`.
- Captura de microfone por dispositivo padrão ou selecionado, com blocos
  próprios e fila limitada.
- Exemplos, tutoriais, testes de integração WAV → Gain → WAV e benchmark
  inicial de processamento e memória.

O fluxo principal é:

```text
arquivo WAV → decoder → blocos Float32 → pipeline → Gain → encoder → WAV Float32
```

Um **frame** contém uma amostra por canal no mesmo instante. Em estéreo, por
exemplo, há duas amostras em cada frame. O pipeline preserva taxa, canais e
quantidade de frames, mas a saída WAV é IEEE Float32: o arquivo não mantém
necessariamente a profundidade PCM original. A conversão de entrada para
Float32 é feita pelo decoder.

Gain aplica `saída = entrada × linear_gain`; `0.5` reduz a amplitude à metade,
`1` mantém a amplitude e `2` amplifica. Não é um valor em decibéis. O efeito
não faz clipping: amostras podem sair do intervalo habitual `[-1, 1]`.

## Começar

É necessário ter CMake, um compilador C++20 e vcpkg disponíveis. Defina
`VCPKG_ROOT` para a instalação do vcpkg:

```sh
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DAUDIO_TOOLKIT_BUILD_TESTS=ON \
  -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

O exemplo de ponta a ponta usa um fixture sintético pequeno:

```sh
./build/examples/full_processing_flow \
  tests/fixtures/reference_stereo.wav 0.5 /tmp/gained.wav
./build/examples/read_wav /tmp/gained.wav
```

O comando informa frames, taxa e canais; a saída tem metade da amplitude do
fixture, dentro da tolerância Float32. Use caminhos de entrada e saída
diferentes. Mais experimentos e comandos estão em
[WAV → Gain → WAV](docs/tutorials/full-processing-flow.md).

## Captura de microfone

O exemplo lista dispositivos, abre o padrão e conta dois segundos de frames.
Também aceita índice do dispositivo e capacidade máxima de bloco:

```sh
./build/examples/capture_audio
./build/examples/capture_audio 0 512
```

O índice é relativo à lista mostrada nessa execução. A disponibilidade depende
do sistema, dispositivo, backend e permissões. Os testes automatizados não
precisam de microfone: usam uma fila e um backend simulados. Veja
[Captura de microfone](docs/tutorials/microphone-capture.md).

## Testes, CI e benchmarks

O conjunto local contém **70 casos de teste CTest**, cobrindo buffers,
processadores, captura simulada, registry, WAV, fluxo completo, erros e
encerramento. A CI nativa compila e testa em Linux, Windows e macOS; há também
uma verificação de links e arquivos da documentação. A captura física é um
smoke test opcional, não uma dependência da CI.

Para executar os benchmarks em Release:

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DAUDIO_TOOLKIT_BUILD_BENCHMARKS=ON
cmake --build build-bench --config Release --parallel
./build-bench/benchmarks/audio_toolkit_benchmarks
```

Os resultados são observações exploratórias, não metas nem gates de CI.
Consulte as [instruções](benchmarks/README.md) e o
[baseline registrado](benchmarks/BASELINE.md).

## Limites atuais

- Há apenas um efeito de processamento, Gain; não há clipping, filtros,
  automação, efeitos externos nem processamento paralelo.
- Não há ABI C estável, bindings Python/Node.js, CLI/TUI, GUI ou distribuição
  instalável.
- O processamento é serial e não promete garantias de tempo real.
- A fila do microfone é limitada; overflow encerra a captura com erro para
  evitar apresentar áudio com amostras silenciosamente perdidas.
- O mapa semântico dos canais pode ser desconhecido; o projeto não deve
  inferir posições de alto-falante apenas pela quantidade de canais.
- O benchmark de referência foi medido em uma máquina e não é comparável
  diretamente a outros computadores.

Veja o [relatório do projeto](RELATORIO_DO_PROJETO.md) para arquitetura,
entregas por issue, validações, números do baseline e próximos limites.

## Estrutura útil

| Caminho | Conteúdo |
| --- | --- |
| `src/core/` | formatos, buffers, processadores, Gain e pipeline |
| `src/core/io/` | adaptadores miniaudio, WAV e captura |
| `examples/` | programas executáveis de demonstração |
| `tests/core/` | testes automatizados unitários e de integração |
| `tests/fixtures/` | fixture WAV e script de regeneração |
| `docs/tutorials/` | guias práticos por fluxo |
| `benchmarks/` | benchmark e baseline inicial |

## Contribuir e licença

O código é licenciado sob [Zero-Clause BSD (0BSD)](LICENSE); leia também as
[notas de licenciamento](docs/licensing.md). Para contribuir, consulte
[CONTRIBUTING.md](CONTRIBUTING.md) e os
[issues](https://github.com/hidekimaesaka/audio-toolkit/issues).
