# Hardware

## Componentes

| Item | Especificação usada |
| --- | --- |
| Placa | ES3C28P, ESP32-S3 N16R8, 16 MB de flash e 8 MB de PSRAM. |
| Tela | IPS de 2,8 polegadas, 240 × 320, controlador ILI9341V por SPI. |
| Toque | Capacitivo, controlador da família FT6336 por I²C. |
| Áudio | Microfone e codec ES8311 da placa, amplificador e alto-falante compatível com a saída. |
| Alimentação | USB de 5 V com cabo de dados. Para uso portátil, bateria e carregador compatíveis com a revisão da placa. |
| Armazenamento | A flash da placa contém o firmware e o modelo de ativação. O microSD não é necessário. |

Confirme a revisão e a pinagem da placa antes de conectar componentes externos. A potência e a impedância do alto-falante devem respeitar a saída do amplificador. Confira polaridade, tensão e circuito de proteção antes de conectar uma bateria. Nunca ligue 5 V diretamente a um GPIO.

## Sinais usados pelo firmware

| Função | GPIO |
| --- | --- |
| LCD | MOSI 11, SCLK 12, CS 10, DC 46, iluminação 45. |
| I²C | SDA 16, SCL 15. |
| Touch | Reset 18 e interrupção 17 para despertar. |
| Áudio I²S | MCLK 4, BCLK 5, WS 7, saída 8, entrada 6. |
| Amplificador | Habilitação 1. |
| Bateria | ADC1 no GPIO 9, considerando divisor de tensão de razão 2. |

A leitura de bateria pressupõe o circuito do divisor usado na placa de referência. A porcentagem é estimada pela tensão. A indicação de cabo conectado e de carregamento exige sinais externos adaptados a 3,3 V.

Os GPIOs de VBUS e CHRG ficam desativados por padrão em `firmware/main/Kconfig.projbuild`. Configure-os apenas depois de verificar o circuito e a polaridade. Sem esses sinais, o firmware não determina o estado real do carregador. O aviso de carga estimada usa tensão estável e não confirma a terminação da carga.

## Suspensão

O menu suspende a placa em modo de sono profundo. O toque pode acordá-la pelo sinal de interrupção. O temporizador pode programar um despertar. O consumo e o funcionamento dependem do circuito de alimentação da unidade.
