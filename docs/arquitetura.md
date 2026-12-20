# Arquitetura

O ESP32-S3 executa a interface, a captura e a reprodução de áudio, a detecção de ativação e as ferramentas locais. O Wi-Fi é usado para serviços de rede.

| Módulo | Responsabilidade |
| --- | --- |
| `main.c`, `session.c` | Estados da sessão, eventos de toque, coordenação e atualização da interface. |
| `mascote.c`, `ui.c`, `canvas.c` | Desenho do mascote e dos menus. |
| `display.c`, `touch.c` | Tela SPI e toque I²C. |
| `audio.c`, `playback_worker.c`, `vad.c`, `wake.c` | Captura, reprodução, detecção de fala e palavra de ativação. |
| `cloud.c` | Comunicação com Gemini para transcrição, respostas e voz. |
| `calculator.c`, `local_words.c` | Cálculo local e reconhecimento experimental de palavras na calculadora. |
| `time_service.c`, `time_intent.c`, `alert_tone.c` | Relógio, temporizador, alarme, interpretação de pedidos e aviso local. |
| `weather.c` | Consulta ao Open-Meteo para São Vicente. |
| `battery.c`, `battery_math.c`, `sleep.c` | Medição estimada de bateria e suspensão. |
| `settings.c`, `provision.c` | Configuração na NVS e recebimento pela USB. |

## Sessão

A tela inicial aguarda toque. O primeiro toque abre uma janela de escuta. Após a resposta, há uma janela de continuidade de 12 segundos. Durante a sessão, a palavra “Olá, ESP” pode reabrir a escuta. Após três minutos sem interação, o toque inicia uma nova sessão.

O controle de microfone interrompe a captura quando silenciado. A suspensão reduz o consumo e a placa pode retornar pelo toque.

## Processamento local e rede

O detector de ativação opera na placa. Uma conversa aceita pode enviar uma gravação ao Gemini para transcrição e resposta. A resposta comum pode ser enviada novamente ao serviço de síntese de voz.

O temporizador iniciado pelo menu usa o relógio monotônico local. Quando solicitado por voz, o pedido é transcrito pelo Gemini e a duração é validada na placa antes da confirmação. O aviso é gerado localmente.

O horário é sincronizado por NTP. A previsão é consultada no Open-Meteo. O modo de calculadora por toque não envia a expressão ao Gemini. A fala na conversa normal pode ser enviada ao serviço.

## Persistência

A NVS guarda configuração de rede, chave, preferências, alarme e padrões opcionais da calculadora. O temporizador pode ser mantido na suspensão planejada, mas é perdido se faltar energia. O áudio bruto não é salvo como arquivo na flash pelo fluxo de conversa.
