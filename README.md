# Lume para ES3C28P

Firmware M2.8 para a placa ES3C28P com ESP32-S3, tela touch e áudio. O mascote exibe estados, atende à palavra de ativação e oferece ferramentas locais. A conversa livre utiliza o serviço Gemini quando configurado.

## Funcionalidades

| Recurso | Funcionamento |
| --- | --- |
| Mascote | Expressões e cores para disponível, escuta, processamento, conversa e atenção. |
| Conversa | Primeiro toque inicia a escuta. Diga “Olá, ESP” para reabrir a janela de fala durante a sessão. Após três minutos sem interação, volte a tocar na tela. |
| Microfone | O controle na tela silencia ou reativa a captura. |
| Calculadora | Operações por toque na própria placa. O reconhecimento experimental por palavras exige treino opcional. |
| Temporizador | Configuração e teste por toque. A contagem e o aviso sonoro são locais. Pedidos por voz usam a transcrição do Gemini. |
| Alarme e relógio | Horário sincronizado pela rede e alarme único configurável na tela. |
| Clima | Previsão de hoje e amanhã para São Vicente, SP, pela internet. |
| Bateria | Estimativa de carga pela tensão e aviso de carga estimada. A indicação de USB e carregamento depende de sinais externos configurados. |
| Suspensão | Entrada pelo menu e retorno pelo toque. Um temporizador ativo pode despertar a placa. |
| Áudio | Reprodução de respostas, bipes e melodia de teste. O volume pode ser ajustado no menu. |

Consulte [hardware](docs/hardware.md), [arquitetura](docs/arquitetura.md) e [consumo de IA](docs/consumo-ia.md) para detalhes.

## Hardware necessário

- Placa ES3C28P com ESP32-S3 N16R8, flash de 16 MB e PSRAM de 8 MB.
- Tela IPS touch, microfone e saída de áudio da placa. Use alto-falante compatível com a saída da sua unidade.
- Cabo USB com dados e alimentação de 5 V para instalação e testes.
- Bateria compatível e circuito de carga adequado, se desejar uso portátil.

O microSD é opcional e não é utilizado nesta versão. Para conversa e clima, é necessária uma rede Wi-Fi de 2,4 GHz com acesso à internet.

## Instalação no Mac

Requisitos para gravar são Python 3, conexão USB e acesso à porta serial. Os binários prontos dispensam a compilação.

Descompacte o pacote em Downloads. No Terminal, execute

```zsh
cd "$HOME/Downloads/Lume_ES3C28P"
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
python scripts/instalar.py --listar-portas
```

Conecte a placa por USB e selecione a porta exibida. Feche o monitor serial antes da gravação.

Para uma instalação completa

```zsh
python scripts/instalar.py --porta /dev/cu.usbmodem101
```

Para atualizar apenas o aplicativo quando a tabela e o modelo já forem compatíveis

```zsh
python scripts/instalar.py --porta /dev/cu.usbmodem101 --somente-app
```

Substitua a porta se necessário. O instalador verifica o chip, a flash e o estado de segurança. Solicita confirmação do modelo, lê um backup privado da flash e pede GRAVAR antes de escrever. A instalação completa grava bootloader, tabela, aplicativo e modelo de ativação. O modo somente aplicativo preserva os demais componentes.

**O backup pode conter senhas e chaves.** Ele fica em `~/Lume-backups`, fora do repositório. Não publique essa pasta.

## Configurar a rede e o serviço

Com o firmware iniciado e o monitor serial fechado

```zsh
python scripts/configurar.py --porta /dev/cu.usbmodem101
```

Informe a rede, a senha e a chave do Gemini nos prompts. A senha e a chave ficam ocultas durante a digitação e são gravadas na NVS da placa. Elas não fazem parte do repositório. A placa reinicia após confirmar a configuração.

## Usar e testar

1. Toque na tela para iniciar e diga uma pergunta. Durante a sessão, diga “Olá, ESP” para chamar novamente.
2. Use o controle do microfone para silenciar ou reativar a captura.
3. Abra o menu para ajustar o volume, suspender, calibrar o toque ou acessar as ferramentas.
4. Em **Tempo e alarme → Temporizador → Teste 3S**, aguarde três segundos. O aviso local toca por cerca de oito segundos e a tela permanece aberta até tocar em OK.
5. Em **Calculadora**, digite a expressão e toque em =. O cálculo por toque funciona sem internet.

A transcrição de pedidos de voz depende da conexão e da cota do Gemini. O temporizador por toque e a calculadora por toque não consomem a API.

## Monitor serial

Com a placa conectada e a gravação encerrada

```zsh
python -m serial.tools.miniterm /dev/cu.usbmodem101 115200 --raw
```

Saia com Ctrl+]. Se a porta mudou, consulte novamente com `python scripts/instalar.py --listar-portas`.

## Restaurar um backup

A restauração substitui toda a flash, inclusive as configurações atuais. Use somente um backup da mesma placa.

```zsh
python scripts/restaurar.py --porta /dev/cu.usbmodem101 --backup "/caminho/da/pasta/do/backup"
```

O caminho deve apontar para a pasta criada pelo instalador. A restauração exige a confirmação RESTAURAR.

## Compilar e testar

Para compilar, instale o ESP-IDF 5.5.4 e carregue o ambiente. No Mac, se estiver instalado em `~/esp/esp-idf`

```zsh
source "$HOME/esp/esp-idf/export.sh"
idf.py -C firmware build
```

O gerenciador de componentes pode baixar dependências na primeira compilação. As versões estão em `firmware/main/idf_component.yml` e `firmware/dependencies.lock`. Para atualizar os binários do pacote após compilar

```zsh
python3 scripts/empacotar_release.py
```

Para executar os testes locais, instale um compilador C disponível como `cc` e execute

```zsh
python3 scripts/testar.py
```

Os testes de computador não substituem os testes de áudio, touch, rede, bateria e suspensão na placa.

## Estrutura

| Pasta | Conteúdo |
| --- | --- |
| `firmware/` | Código C, configuração ESP-IDF e testes. |
| `release/` | Imagens prontas e manifesto com tamanhos e SHA-256. |
| `scripts/` | Instalação, configuração, restauração e testes. |
| `docs/` | Hardware, arquitetura e consumo do serviço. |
| `licenses/` | Licenças e avisos dos componentes de terceiros. |

## Segurança

Não inclua credenciais, arquivos NVS ou backups no Git. A configuração é armazenada na flash da placa. Sem criptografia de flash, acesso físico pode permitir sua leitura. Proteja o dispositivo e os backups.

As bibliotecas e modelos de terceiros mantêm suas licenças e atribuições em `licenses/`.

## ⚠️ Atenção ao consumo do Gemini

O Lume utiliza a API Gemini para transcrever a fala, gerar respostas e sintetizar a voz (TTS).

Cada interação de conversa pode gerar duas chamadas à API, aumentando o consumo da cota e os possíveis custos.

### Como economizar

- Utilize a calculadora por toque.
- Configure temporizadores diretamente pelo menu.
- O aviso sonoro do temporizador é gerado localmente.
- A palavra de ativação “Olá, ESP” é detectada na própria placa.

Essas operações locais não consomem a API Gemini.

### Limites e custos

A síntese de voz (TTS) pode consumir uma cota específica do modelo utilizado. Mesmo poucas conversas podem atingir limites de uso.

Quando a API retorna o erro HTTP 429, o Lume exibe **LIMITE DA API**.

Consulte o painel do Google AI Studio para acompanhar o consumo, os limites e a cobrança aplicável à sua conta.

O firmware não contabiliza custos nem garante gratuidade. As cotas e tarifas dependem do modelo e do plano contratado.