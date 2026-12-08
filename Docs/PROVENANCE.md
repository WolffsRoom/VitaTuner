# VitaTuner — origem do código e atribuições

Autor do desenvolvimento do VitaTuner: Wolff's Room. Base: GrapheneCt/PSVshellPlus, commit local b70f1c7fe78882ff1327d50ccd703b0ea429076e, licença MIT. O arquivo LICENSE original permanece intacto. O checkout de desenvolvimento mantém a referência upstream. O código do VitaTuner é publicado exclusivamente em https://github.com/WolffsRoom/VitaTuner, sem alterações enviadas ao upstream.

## Repositórios locais consultados

| Referência | URL registrada no Git | Revisão local |
|---|---|---|
| PSVshell-original | [https://github.com/Electry/PSVshell.git](https://github.com/Electry/PSVshell.git) | 9a47b0eb22c60bdbddd8c7b5c9f1218c7e8a3037 |
| PSVshell-RaanGi | [https://github.com/RaanGi/PSVshell.git](https://github.com/RaanGi/PSVshell.git) | 10f67095aa06c61cd264ef0148957e9ed50d2f8f |
| henkaku-reference | [https://github.com/henkaku/henkaku.git](https://github.com/henkaku/henkaku.git) | 784e483f3a81346ccdd0cef8b5405f899bc91b3c |
| engram-reference | [https://github.com/chazzarchibald-ops/engram-vita.git](https://github.com/chazzarchibald-ops/engram-vita.git) | 300de9408079b3c8b4d40b4589b11fadb5961a53 |
| Vita-Development-Suite-Ext | [https://github.com/GrapheneCt/Vita-Development-Suite-Ext.git](https://github.com/GrapheneCt/Vita-Development-Suite-Ext.git) | fe47f5cc1fc88fe7a2bd62192c4e775e4db1d231 |

- **GrapheneCt/PSVshellPlus:** base efetivamente modificada. Kernel de clocks e locks por processo, integração SceShell/Quick Menu, layout do HUD, perfil binário PSVS0300, monitoramento de CPU/memória/Venezia, exports e infraestrutura de build. Preservar autoria e MIT.
- **Electry/PSVshell:** crédito do upstream para layout de HUD; referência para comportamento de overclock. Não confundir formatos de perfil PSVshell e PSVshellPlus.
- **RaanGi/PSVshell:** checkout de referência para comparação; nenhuma incorporação específica de código foi confirmada pela revisão atual.
- **henkaku/henkaku:** referência local de integração com SceSettings, hooks de XML/registro e atributo hint. Implementação VitaTuner em PSVshellPlus_Settings; revisar licença do checkout antes de redistribuir qualquer trecho derivado. Não distribuir o checkout junto com o plugin.
- **engram-vita:** referência estudada no diagnóstico de coexistência. Não é dependência runtime; incorporação de código não confirmada. Foi desativado durante investigação, não considerado causa comprovada.
- **Vita-Development-Suite-Ext:** cabeçalhos e stubs para PAF, interfaces e APIs privadas. A pasta extraída _deps/vdsuite-ext/sdk não é checkout próprio: git -C nela retorna repositório pai, não revisão do SDK extraído.
- **VDSuite:** arquivos de ferramentas e bibliotecas em _deps (versões 0.5.0/0.6.0, toolchains 0.1.3/0.1.4, módulos CMake 0.1.0). Versões identificadas pelo nome dos arquivos; origem exata de cada ZIP não confirmada.
- **SDK Sony 3.570 / SNC, acdc, vita-unmake-fself, vita-make-fself:** ferramentas locais de compilação, conversão e verificação ARM ELF/FSELF/RCO. Não distribuir SDK proprietário ou ferramentas sem autorização.

## Desenvolvimento próprio do VitaTuner

| Área | Arquivos principais | Mudança |
|---|---|---|
| Kernel | info.c, info.h, main.c, lib.emd | Histórico de frame time, timestamps, benchmark, exports adicionais; clock.c de base mantido |
| HUD | hud.cpp/h, RCO | FPS, horizontal, aparência, posição, proteção OLED, gráfico selecionável e compartilhado; CPU/GPU/XBAR no Full |
| Quick Menu | impose.cpp/h | Seletor HUD/métrica/perfil, benchmark, modos de interface, remoção de controles globais |
| Perfis | profile.cpp/h, Shared/profile* | Validação, escrita com backup, global opt-in, importação PSVS0300 |
| Configuração | PSVshellPlus_Settings, Shared/preferences*, Shared/experience* | Injeção XML nativa, configurações, menus paginados, hints |
| ACE | tracker.cpp, Shared/ace*, Shared/clock_memory*, Shared/experience* | Controle adaptativo, memória por jogo, meta automática heurística, políticas de bateria |
| Benchmark | Shared/benchmark*, tracker.cpp, settings.c | Histograma, lows aproximados, CSV/JSON, último resultado, comparação com anterior |
| Sessões | Shared/session_stats*, tracker.cpp, settings.c | Tempo amostrado, FPS e corrente de descarga acumulados por título |
| Tradução | Localization, Shared/localization.h, localization_ui.h | Catálogos externos UTF-8 em 20 idiomas; fallback inglês |
| Ferramentas | Tools/, Tests/ | Build SNC, verificação FSELF, testes host, roadmap e diagnósticos |

A revisão de origem acima identifica a base upstream. O snapshot publicado inclui também os novos arquivos. Não foi feita auditoria linha a linha de todos os repositórios externos; as atribuições refletem o código local observado, créditos existentes e referências identificadas.

## Ícones v0.3.4
Firmware local consultado por FTP em vs0:/vsh/shell/impose_plugin.rco e power_manage_plugin.rco (somente leitura). acdc falhou ao decompilar impose_plugin e não descompactou várias texturas do segundo. Nenhuma textura do firmware foi incorporada ao release. Ícones próprios desenhados programaticamente em PNG 80x80, estilo monocromático, usando o estilo plane nativo já utilizado pelo plugin. A ponte de gesto utiliza APIs de driver identificadas nos stubs VDSuite locais, não código de outro plugin.

## Pesquisa de clocks intermediários
RaanGi/PSVshell (checkout 10f6709) e PR Electry/PSVshell #28: oito pontos de CPU adicionais encontrados. Divergência dos argumentos da função Pervasive em relação à base GrapheneCt; licença do fork ainda a verificar. Nenhum código do fork incorporado. Referências e tabela em ADVANCED-CLOCK-RESEARCH.md.

## Publicação v0.45

Snapshot dos módulos, políticas compartilhadas, recursos, localizações, instalador e aplicativo de validação. SDKs, arquivos de firmware consultados, ferramentas proprietárias, binários gerados e dados privados de testes não são distribuídos no repositório. O código HENkaku referenciado mantém sua atribuição e licença em HENkaku-LICENSE.txt. A identificação da página de bloqueio foi pesquisada com referência ao Engram, sem dependência do plugin em runtime.
