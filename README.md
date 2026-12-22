# chiaki-ng com teclado e mouse

Jogue PS4/PS5 pelo Remote Play no PC **só com teclado e mouse**, sem DualSense nem outro controle.

> Fork **não oficial** do [chiaki-ng](https://github.com/chiaki-ng/chiaki-ng). Problemas com esta versão não devem ser relatados ao projeto original. Sem vínculo com a Sony.

## Baixar

1. Baixe o `.zip` em [Releases](../../releases/latest) (Windows 10/11 de 64 bits).
2. Extraia a pasta inteira e abra `chiaki.exe`. Não precisa instalar.
3. Registre o seu console como no chiaki-ng normal ([guia, em inglês](https://chiaki-ng.github.io/chiaki-ng/)).

O programa não é assinado, então o Windows pode mostrar um aviso na primeira vez. As configurações são compartilhadas com o chiaki-ng instalado no mesmo PC.

## Comandos padrão

| Controle | Teclado e mouse |
|---|---|
| Analógico esquerdo | W A S D (Caps Lock anda devagar) |
| Analógico direito (câmera) | Mouse, ou I J K L |
| R2 / L2 | Botão esquerdo / direito do mouse |
| R1 / L1 | F / Q |
| L3 / R3 | Shift / botão do meio |
| ✕ / ○ / □ / △ | Espaço / C / R / E |
| Direcional | Setas |
| Options / Share / PS | Esc / B / Home |
| Clique no touchpad | Tab |
| Deslizar no touchpad | Segurar G e mover o mouse |
| **Modo direção** (liga e desliga) | V |
| **Modo voo** (liga e desliga) | X |

### Carros, helicópteros e aviões

Aperte a tecla do modo ao entrar no veículo e de novo ao sair. O mouse continua sendo a câmera.

| Tecla | Modo direção (V) | Modo voo (X) |
|---|---|---|
| W / S | Acelerar / frear (R2 / L2) | Subir / descer, ou acelerar / frear o avião (R2 / L2) |
| A / D | Virar (analógico esquerdo) | Girar para os lados (L1 / R1) |
| Setas | Direcional | Inclinar (analógico esquerdo) |
| I J K L | Analógico direito | Direcional |

O modo voo segue os controles de jogos como GTA V. Outros jogos podem usar botões diferentes.

**F9** solta e prende o mouse. **Ctrl+O** abre o menu, com as barras **Mouse** e **Aim** (mira). Tudo pode ser trocado em `Settings -> Keys`.

## Ajuste do mouse

O console só recebe um analógico, então o jogo limita a velocidade de giro da câmera. Para o melhor resultado:

- Coloque a sensibilidade da câmera do jogo no máximo e desligue a aceleração e a assistência de mira, se houver.
- Ajuste **Mouse** (câmera) e **Aim** (com L2 apertado) durante o jogo, com Ctrl+O.
- Os outros ajustes estão explicados na [documentação (em inglês)](docs/setup/controlling.md#keyboard-and-mouse).

Não há sensor de movimento (giroscópio) pelo mouse.

## Licença

AGPL-3.0 com exceção para OpenSSL, a mesma do projeto original. Veja [COPYING](COPYING).

---

*Abaixo, o README original do chiaki-ng. Os downloads "oficiais" citados nele não incluem o suporte a teclado e mouse deste fork.*

![chiaki-ng Logo](gui/res/chiaking-logo.svg)

# [chiaki-ng](https://chiaki-ng.github.io/chiaki-ng/)

An open source PlayStation remote play project serving as the next-generation of Chiaki with improvements and ongoing support now that the original Chiaki project is in maintenance mode only. [Click here to see the accompanying site for documentation, updates and more](https://chiaki-ng.github.io/chiaki-ng/).

## Discord
[chiaki-ng community Discord](https://discord.gg/tAMbRuwXDH)

## Official downloads
Only download chiaki-ng from these sources:

- [GitHub Releases](https://github.com/chiaki-ng/chiaki-ng/releases)
- [Flathub](https://flathub.org/apps/io.github.streetpea.Chiaki4deck)
- winget: `winget install --id=StreetPea.chiaki-ng -e`
- Homebrew: `brew install --cask streetpea/streetpea/chiaki-ng`

Other websites offering chiaki-ng downloads, such as chiaki-ng.com, are not run by this project, and we can't vouch for the files they serve.

## Disclaimer
This project is not endorsed or certified by Sony Interactive Entertainment LLC.

Chiaki is a Free and Open Source Software Client for PlayStation 4 and PlayStation 5 Remote Play
for Linux, FreeBSD, OpenBSD, Android, macOS, Windows, Nintendo Switch and potentially even more platforms.
