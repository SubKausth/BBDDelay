# BBD Delay (VST3)

Delay analógico **Bucket-Brigade Device** para **FL Studio**, **Ableton Live** e qualquer DAW com suporte a VST3 (Windows e macOS).

## Como o plugin imita um BBD de verdade

| Característica do BBD | Como aparece aqui |
|---|---|
| Fila de capacitores movida por um clock | A linha só avança nos "ticks" de um clock simulado: `atraso = (estágios / 2) / fclk` |
| Timbre quente, repetições que escurecem | Filtros anti-alias e de reconstrução (24 dB/oitava) acompanham o clock: quanto mais longo o delay, menor o clock e mais escuro o som |
| Tempos mais curtos que o digital | Chip de 1024 (até ~150 ms), 2048 (até ~300 ms) ou 4096 estágios (até ~600 ms) |
| Mexer no tempo muda a afinação | O knob TIME altera o clock em tempo real (com um glide de ~120 ms) |
| Auto-oscilação | FEEDBACK vai até 110 %, com saturação suave no laço |
| Chorus / flanger / vibrato | Tempos curtos + MOD RATE / MOD DEPTH (o LFO modula o clock) |
| Ruído e saturação do chip | NOISE e DRIVE |

## Controles

TIME · SYNC + divisão (1/16 … 1/2, tercinas e pontuadas; se o valor não couber no chip, dobra/divide o tempo) · FEEDBACK · MIX (potência constante) · TONE (filtro no feedback) · DRIVE · NOISE · MOD RATE · MOD DEPTH · WIDTH (defasagem do LFO entre L e R) · OUTPUT · CHIP · PING-PONG.

Duplo clique em um knob volta ao valor padrão.

## Como obter o `.vst3`

### Opção A: GitHub Actions (mais fácil, sem instalar nada)
1. Crie um repositório no GitHub e envie esta pasta.
2. Aba **Actions** → o workflow **Build VST3** roda sozinho (ou use *Run workflow*).
3. Baixe os artefatos **BBD-Delay-VST3-Windows** e **BBD-Delay-VST3-macOS**.

### Opção B: compilar localmente
Requer CMake ≥ 3.22 e um compilador (Visual Studio 2022 no Windows, Xcode no macOS). O JUCE 8.0.8 é baixado automaticamente.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

O plugin sai em `build/BBDDelay_artefacts/.../VST3/BBD Delay.vst3`.
Opcional: `-DBBD_BUILD_STANDALONE=ON` gera também um app para testar sem DAW.

## Instalação

**Windows:** copie `BBD Delay.vst3` para `C:\Program Files\Common Files\VST3\`
**macOS:** copie para `/Library/Audio/Plug-Ins/VST3/` (ou `~/Library/Audio/Plug-Ins/VST3/`)

Se o macOS bloquear o plugin por não ser notarizado: `xattr -cr "/Library/Audio/Plug-Ins/VST3/BBD Delay.vst3"`

**FL Studio:** *Options → Manage plugins → Find installed plugins* (ou "Find plugins" com a pasta VST3 marcada). Depois procure "BBD Delay" no Plugin database → Installed → Effects.
**Ableton Live:** *Preferences → Plug-ins → Use VST3 System Folders* ligado, depois *Rescan*. O plugin aparece em Plug-ins → VST3.

## Testes do motor DSP

O motor (`Source/BBDDelay.h`) não depende do JUCE e tem testes próprios (tempo do eco, feedback, banda vs. clock, qualidade de sinal, estabilidade com feedback 110 %, ping-pong, desempenho):

```bash
g++ -O2 -std=c++17 Tests/dsp_test.cpp -o dsp_test && ./dsp_test
```

## Estrutura

```
Source/BBDDelay.h        motor DSP (clock, filtros, feedback, modulação)
Source/PluginProcessor.* parâmetros, sync com o BPM do host, estado
Source/PluginEditor.*    interface
Tests/dsp_test.cpp       testes do motor
.github/workflows/       build automático Windows + macOS
```
