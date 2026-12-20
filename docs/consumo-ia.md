# Consumo de IA

O consumo do Gemini depende do áudio enviado, do tamanho das respostas, do modelo e da síntese de voz. O firmware não mede custo monetário nem garante uso gratuito.

| Ação | Uso do Gemini |
| --- | --- |
| Toque, detecção de “Olá, ESP” e menus | Nenhuma chamada. |
| Calculadora por toque | Nenhuma chamada. |
| Temporizador por toque e aviso sonoro | Nenhuma chamada. |
| Pergunta na conversa normal | Uma solicitação de conteúdo e até uma solicitação adicional de voz. |
| Temporizador pedido por voz | Uma solicitação de conteúdo para transcrever. A confirmação e o aviso são locais. |
| Relógio e clima pedidos por voz | A fala passa pelo Gemini. O clima consulta também o Open-Meteo e a resposta pode usar síntese de voz. |

Uma solicitação pode falhar antes da etapa de voz. O erro HTTP 429 aparece como LIMITE DA API e pode indicar limite de taxa ou cota. Verifique o uso e os limites por modelo no painel do provedor. O firmware não registra uma contagem consolidada de tokens ou um valor faturado.

Para economizar, use as ferramentas por toque quando possível. Respostas curtas reduzem o texto solicitado, mas não eliminam o custo de áudio e de chamadas. A disponibilidade do nível gratuito e as tarifas podem mudar.
