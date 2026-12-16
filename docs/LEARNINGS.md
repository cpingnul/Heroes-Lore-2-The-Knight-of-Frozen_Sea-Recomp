# LEARNINGS — Heroes Lore 2: The Knight of Frozen Sea

## Sessão 1 (Análise do JAR e Scaffolding Inicial)
- **Estrutura do Pacote Original:**
  - Arquivo: `Heroes_Lore_2_The_Knight_of_Frozen_Sea_J2ME_Port_v1_0_2_EN_240x320.jar` (917.273 bytes).
  - Vendedor: *Hands-On Mobile Korea Ltd.*
  - Perfil: MIDP-2.0, CLDC-1.1.
  - MIDlet Principal: `rpg.RPGHero2` (localizado em `rpg/RPGHero2.class`).
  - Total de classes: 109 classes (96 classes ofuscadas na raiz de `a.class` até `cr.class`, classes da SKT Telecom `com.skt.m.*`, classes XCE `com.xce.*`, e `rpg.RPGHero2`).
- **Particularidades Técnicas Preliminares:**
  - Presença de classes de extensões móveis coreanas (`com.skt.m.AudioClip`, `com.skt.m.AudioSystem`, `com.skt.m.Device`, `com.xce.io.XFile`). O emulador/camada MIDP precisará fornecer stubs ou implementações dessas APIs caso o jogo as invoque para som ou vibração.
  - A resolução base de tela é 240x320 (proporção 3:4 clássica).

## Sess�o 2 (Marco 0 � boot, t�tulo e fluxo inicial)
- **Toolchain:** MSYS2 UCRT64 n�o est� no PATH. Usar `$env:PATH="C:\msys64\ucrt64\bin;$env:PATH"` (build E execu��o � as DLLs SDL2 v�m dali). Cuidado: com esse PATH, `python` aponta para o Python do MSYS (sem Pillow) � rodar convers�es de imagem num comando separado.
- **CMake:** `find_package(SDL2_mixer)` precisa linkar via alvo `SDL2_mixer::SDL2_mixer` / PkgConfig; usar s� `${SDL2_MIXER_LIBRARIES}` deixa `Mix_*` sem link.
- **As classes `com.skt.m.*` e `com.xce.*` s�o Java real dentro do JAR** (AudioClipImpl sobre `Manager/Player`, XFile sobre RMS). N�o precisam de stubs nativos; s� das APIs padr�o (`Hashtable`, `Player.setMediaTime`, etc.).
- **Armadilha cr�tica:** o class loader (`vm.cpp` ~L289) SUBSTITUI m�todos do JAR por natives registrados com a mesma chave `Classe.metodo:desc`. Os hooks de Wind of Soltia (`aj.a`, `bl.a`, `bf.a`, `bx.a`, `be.a`) colidem com nomes ofuscados do HL2 ? foram desativados. Widescreen/OTA/idiomas s� voltam ap�s re-an�lise por classe.
- **Auditoria de APIs:** `tools/audit_natives.py` lista chamadas `java/*`/`javax/*` do bytecode sem native registrado (falsos positivos: chamadas de interface resolvidas por classe concreta, e classes `com/*` que s�o do JAR).
- **Natives adicionados:** `Throwable.<init>/getMessage`, `Object.wait/notify`, `String.concat/getBytes/hashCode/lastIndexOf/<init>([B)`, `Hashtable` (novo `K_HASH`), `Vector.firstElement/removeElement`, `Thread.<init>()/run`, `ByteArrayInputStream.available`, `Canvas.repaint(IIII)`, `Connector.open` (lan�a IOException), `MIDIControl`.
- **Threads:** o runner agora invoca `Thread.run()` virtual (subclasses de Thread funcionam; o native delega ao `Runnable`).
- **Teste automatizado:** build com `-DHL_DEV_SCREENSHOTS` (dir `build_shot`) salva BMPs e injeta FIRE(53) nos frames 330/420/510/600/690; `tools/input_test.ps1`. `SendKeys` n�o funciona (foco do SDL).
- **Fluxo validado (frames):** logo Hands-On ? t�tulo "Heroes Lore 2 v1.0.2" ? New Game ? slot ? estilo de combate (Berserker/Claire) ? cutscene inicial com mapa de Sindraf.

## Sessao 3 (Calibracao de Controles, True Widescreen 16:9 Dinamico e Bezel Frozen Sea)
- **Mapeamento de Teclas do HL2 (bd.java e cd.java):**
  - No Canvas do HL2, keyPressed intercepta a tecla -7 (RSK) e converte em 8. A tecla 8 aciona u.void_a((byte)6), que abre o Menu Principal/Inventario.
  - A tecla 42 ('*') aciona u.a((byte)3, (byte)11, (byte)3), que abre o Minimapa da Regiao. No HL1 o minimapa era '0', mas no HL2 '0' (48) consome a pocao rapida selecionada e '#' (35) cicla entre os slots de pocoes.
  - O botao START no gamepad estava mapeado para -8 (CLR no HL1, ignorado no HL2). Corrigido para -7 (Menu Principal).
  - O botao SELECT / BACK no gamepad e a tecla M no teclado enviavam 48. Corrigidos para 42 ('*'), abrindo o Minimapa imediatamente.
  - No teclado, adicionadas as teclas Escape, Tab, E, I e Backspace mapeadas para -7 (Menu Principal).
- **True Widescreen (16:9 / 568x320) e Alinhamento:**
  - O desalinhamento (graficos colados a esquerda e barra preta a direita) ocorria porque a janela SDL ja criava o framebuffer em 568x320, mas o motor Java permanecia com as variaveis estaticas em 240x320.
  - No HL2, as classes de controle de viewport sao:
    - com.xce.lcdui.XDisplay: width (568) e height2 (320).
    - bw: g (568), h (320), i (284) e j (160).
    - bd: a / var_int_a (568), b / var_int_b (294), c / var_int_c (276), d / var_int_d (147), com flags de redesenho a, b, c, q.
    - u: posicoes da camera b e d deslocadas por deltaC.
    - ah.java: o renderizador de tiles calcula colunas por (bd.var_int_a - n3 - 1) / 16. Com bd.var_int_a = 568, renderiza o mapa de ponta a ponta sem cortes.
    - O HUD em bd.java calcula n4 = (bw.g - 120) >> 1 e preenche fillRect(0, n3, bw.g, 26), centralizando as barras e decorando com gargulas em 16:9 real.
  - VM::findField foi aprimorado para suportar fallback por nome simples quando a busca no mapa de descritores nao encontra correspondencia exata.
  - Chamada explicita de Platform::updateViewport(vm) adicionada logo apos o startApp() no main.cpp.
- **Bezel (Moldura) Tematico de Frozen Sea:**
  - Criado script procedural tools/generate_bezel_textures.py adaptado para Heroes Lore II: The Knight of Frozen Sea.
  - Coluna esquerda: Medalhao sagrado envolto em nevoa gelada, espada runica, runas em ciano brilhante e inscricao '• FROZEN SEA •'.
  - Coluna direita: Placa superior em ouro 'HEROES LORE II / KNIGHT OF FROZEN SEA', cartucho heraldico oficial de preservacao com creditos a David Kalil Braga (C++17) e EA Mobile • Hands-On Mobile Korea (2007).
  - Texturas geradas em 1080p e salvas em assets/ui/ e build/assets/ui/.

## Sessao 4 (Multiplataforma, Isolamento de Pacotes e CI/CD GitHub Actions)
- **Isolamento Completo contra Conflitos com Heroes Lore 1:**
  - Android: `applicationId` e `namespace` definidos como `com.davidbraga.heroeslore2`. O `provider` authority foi isolado como `com.davidbraga.heroeslore2.provider` em `AndroidManifest.xml` e no método `installApk` em `SDLActivity.java` (evitando erro de `INSTALL_FAILED_CONFLICTING_PROVIDER`).
  - Nintendo Switch: TitleID definido como `0100484C32000000` (representando 'HL2' em ASCII hex). Nome do binário/NRO: `heroes_lore_2.nro`.
  - Linux: Binário `heroes_lore_2`, Desktop Entry `heroes_lore_2.desktop`, e AppImage `heroes_lore_2_linux_x86_64.AppImage`.
  - Windows: Binário `heroes_lore_2.exe` e arquivo ZIP portátil `heroes_lore_2_windows_x64.zip`.
  - Pastas de Dados e RMS: `Platform::getStorageDir()` no Linux agora usa `.local/share/heroes_lore_2` e no Switch `sdmc:/switch/heroes_lore_2`.
  - Cloud Save: Pasta no Google Drive isolada como `'Heroes Lore II - The Knight of Frozen Sea'` e arquivo `heroes_lore_2_save.json`, com rotina de scan dinâmica para qualquer arquivo `.rms`.
  - Auto-Updater: Endpoint atualizado para o repositório `davidkalil10/Heroes-Lore-2-The-Knight-of-Frozen_Sea-Recomp`.
- **Pipeline CI/CD no GitHub Actions (`.github/workflows/build.yml`):**
  - Configurado com 4 jobs concorrentes de build nativo: `build-switch` (devkitpro/devkita64), `build-windows` (MSYS2 UCRT64), `build-linux` (Ubuntu 22.04 + appimagetool), e `build-android` (Java 17 + Gradle 8 + NDK 26).
  - Artefatos enviados via `actions/upload-artifact@v4` no push para a branch `main` sem criação de release ou tag, viabilizando testes antecipados antes da publicação oficial.
- **Menu de Opções Unificado no Heroes Lore 2 (`l.class`):**
  - Diferente do Heroes Lore 1 onde o menu de opções era `be.class`, no Heroes Lore 2 tanto o menu de título (*Settings*, instanciado por `bg.java:64`) quanto o in-game (*System -> Options*, instanciado por `ad.java:54`) compartilham a classe `l.class` (`l` extends `g`).
  - O campo `this.a` booleano indica o contexto: `false` para o Menu de Título e `true` para o Menu In-Game.
  - O construtor original inicializa `this.i = 5` (quantidade de opções). Através dos hooks nativos `l_init_native`, `l_a_native` e `l_draw_native`, o total de itens foi expandido para 8 (`this.i = 8`).
  - O loop de navegação herdado de `g.class` (`boolean_c(n2, n3)`) gerencia automaticamente o ciclo de seleção de 0 a 7, e o método `l_cursor_native` (`l.b:(II)V`) renderiza as setas animadas `<` e `>` perfeitamente alinhadas a cada linha.
  - A renderização gráfica (`l_draw_native`) utiliza o motor original de fontes do jogo (`bk.a`) e a biblioteca de strings do JAR (`as.var_e_a`), desenhando:
    - Linha 5: **FPS** (15 FPS como padrão nostalgia J2ME, alternável para 30 FPS turbo fluido via `Platform::toggleFps()`).
    - Linha 6: **Tela** (Modo Auto como padrão, adaptando dinamicamente para 16:9 widescreen se a tela for horizontal ou 3:4 se for vertical, alternável para 3:4 e 16:9 via `Platform::nextAspect()` / `prevAspect()`).
    - Linha 7: **Nuvem** (Google Drive Cloud Save RFC 8628 via `Platform::openCloudSave()`).
  - Tanto no Menu de Título quanto In-Game, o botão RSK / Voltar / Cancelar (`-7`, Backspace, Esc, Gamepad B) salva as configurações no RecordStore `/o` e retorna suavemente para a tela anterior.

## Sessão 5 (Correções Críticas nos Menus, Botão Back e Arquitetura de Saves XFile)
- **Causa Raiz do Crash no Menu de Título (`l_draw_native`):**
  - O método `g.a(Graphics)` é um método de instância herdado de `g.class` e espera 2 argumentos na VM: slot 0 é a referência do próprio objeto (`this` / `selfObj`) e slot 1 é o `Graphics` (`gObj`).
  - No código anterior, estava sendo passado apenas `aArgs[1]` com `aArgs[0].o = gObj;`, o que fazia a VM usar o ponteiro do Graphics como se fosse a instância de `g`, lendo memória inválida na pilha e gerando crash imediato ao abrir Settings no título.
  - Corrigido passando `aArgs[2]` com `aArgs[0].o = selfObj; aArgs[1].o = gObj;`.
- **Causa Raiz do Botão Back/RSK Mudando Opções em vez de Voltar:**
  - No código original do Canvas (`cd.java:61` e `bd.java:75`), a tecla `-7` (RSK / Back) é interceptada e convertida para `8` antes de ser despachada para os menus (`if (n2 == -7) { n2 = 8; }`).
  - Em `l.java` original, a condição `if (n3 == 53 || n2 == 8 || n3 == 8)` é a forma de fechar o menu e salvar as opções.
  - Como o hook nativo tratava `8` no mesmo ramo de confirmação de ação ('5' / Enter), quando o cursor estava sobre as novas opções (FPS no item 5, Tela no item 6 ou Nuvem no item 7) e o jogador apertava Back, o código interpretava como confirmação e ficava ciclando as opções em vez de fechar.
  - Além disso, o método de fechamento invocava `parent.b(2)` com descritor de byte `"b:(B)V"`, mas em `g.class` a assinatura do método é `"b:(I)V"` (inteiro). Com isso, `findMethod` retornava nulo e o submenu `parent.b` nunca era desativado.
  - Corrigido separando o tratamento da tecla `8` / `-7` / Esc como Voltar prioritário em qualquer posição, limpando explicitamente o submenu com `parent.b = nullptr` e invocando `parent.b(2)` com a assinatura correta `b:(I)V`.
- **Arquitetura de Saves do Heroes Lore 2 (`com.xce.io.XFile`):**
  - Ao contrário do Heroes Lore 1 (que gravava arquivos `_k.rms`, `_s.rms`, `_w.rms`), o Heroes Lore 2 grava seus arquivos através da classe `com.xce.io.XFile`.
  - O método `XFile.rmsName(String path)` calcula `n = (path.hashCode() & Integer.MAX_VALUE)` e gera nomes de RecordStore no formato `"XF" + n`.
  - Arquivos gerados no disco:
    - `/g1` -> `XF48409.rms` (Slot 1 de jogo)
    - `/g2` -> `XF48410.rms` (Slot 2 de jogo)
    - `/g3` -> `XF48411.rms` (Slot 3 de jogo)
    - `/n1` -> `XF48626.rms` (Metadados do Slot 1)
    - `/n2` -> `XF48627.rms` (Metadados do Slot 2)
    - `/n3` -> `XF48628.rms` (Metadados do Slot 3)
    - `/cf` -> `XF48338.rms` (Configurações do sistema)
  - Criptografia e Decodificação do Nível: os dados dos slots usam criptografia XOR com verificação de paridade via `cb.java` e chaves fixas em `u.java` (`m = {5, 71, 24, 59, 43, 16}`, `n = {14, 26, 72, 10, 28, 98}`, `o = {67, 12, 35, 68, 91, 43}`). O nível autêntico do herói é obtido decodificando o bloco 2 com a chave `n[1] = 26` (`rec[off2 + 2] ^ 26`).
  - O `Platform::getRmsDir` e o `CloudSave` foram atualizados para reconhecer e empacotar todos esses arquivos, exibindo corretamente o status dos slots (ex: "Slot 1 (Nv. 1)") e sincronizando com o Google Drive.





## Sessao 6 (Touch, 16:9 retrato e teclas do menu de opcoes)
- **Retrato 16:9 esticado:** `calculateLayout` fixava o gameRect em 240x320 (3:4) mesmo com `g_screenWidth` = 568. Agora usa `g_screenWidth x g_screenHeight` (area de jogo mais larga e baixa, sem distorcer).
- **Botoes MENU/MAPA touch:** o HL2 nao usa -8 (CLR) nem 48 ('0' = pocao). Menu = -7 (Canvas converte em keyCode 8) e Mapa = 42 ('*').
- **gameAction x keyCode em `l.a(II)`:** parametros = (gameAction, keyCode). O keyCode 53 produz gameAction FIRE(8) e D-Pad cima produz gameAction 1 (UP). Testar `n2 == 8` como Back ou `n2 == 1` como confirmar quebrava navegacao e '5'. Back = keyCode 8/-7/-8/27; confirmar = keyCode 53/-5/13/32.
- **Modais no Android:** `SDL_GetWindowSize` pode diferir de `SDL_GetRendererOutputSize` (espaco em que o modal e desenhado) e o toque tambem gera `SDL_MOUSEBUTTONDOWN` com `which == SDL_TOUCH_MOUSEID` (duplicado). Modais devem usar o renderer output size e ignorar mouse sintetico.

## Sessao 7 (Restauracao de Save, Cache XFile.store e Identificacao de Classes HL2)
- **Cache Estatico em `com.xce.io.XFile.store`:**
  - A classe `XFile` possui o campo estatico `private static final Hashtable store = new Hashtable();`.
  - Ao abrir qualquer arquivo para leitura (`mode = 1`), se a chave do arquivo ja existe em `store`, ele retorna os bytes da memoria sem ler do disco (`loadRms`).
  - Durante o processo de restauracao do save da nuvem, os arquivos `.rms` eram reescritos em disco com sucesso, mas o jogo mantinha os bytes em cache.
  - Corrigido implementando `Hashtable.clear:()V` nas natives da VM e limpando `XFile.store` explicitamente durante o reload apos a restauracao.
- **Transição de Sessão In-Game para o Title Screen:**
  - O código herdado do jogo 1 tentava invocar metodos inexistentes de `n.class` e `bu.class` (`ao.class`, `bu.d()`, etc.).
  - No Heroes Lore 2, a transicao e encerramento de sessao ativo sao feitos por:
    1. Parar audios da sessao ativa via `ak.c()`.
    2. Descartar instancia do titulo anterior via `bg.void_a()`.
    3. Definir `u.var_int_a = 2` (modo Title Screen) e limpar `u.var_byte_d = 0`.
    4. Invocar `bg.bg_a()`, que executa `u.var_u_a.k()` (re-escaneando os slots de save em disco e atualizando `u.var_byte_b > 0` para habilitar o botao "Continue").
    5. Reinicializar o canvas `bd` com `bd.g = true` e tocar tema do titulo com `ak.b(1)` / `ak.a()`.
    6. Fechar o modal do Cloud Save via `closeModal()`, levando o jogador diretamente para o Menu de Titulo pronto.
- **Decodificacao de Classes do Heroi em `XF48409..11.rms` (`/g1..3`):**
  - O Bloco 1 (decriptado com a chave `m = {5, 71, 24, 59, 43, 16}`) armazena o ID da classe no indice 4: `rec[2 + 4] ^ 16`.
  - Os IDs mapeiam diretamente para os estilos de combate de `hero.tdf`:
    - `0`: Berserker
    - `1`: Cavaleiro (Knight / Cavaliere / Caballero)
    - `2`: Ladino (Rogue / Ladro / Pícaro)
  - O resumo local e da nuvem agora exibe a classe e o nivel em formato rico: `"Slot 1: Cavaleiro (Nv. 15)"`.
- **Estrutura de Instâncias na VM (`hl::Instance` vs `hl::ClassInfo`):**
  - Na VM (`src/vm/vm.h`), `ClassInfo` define os metadados dos campos em `std::vector<FieldInfo> fields`.
  - Já uma instância de objeto em execução (`struct Instance : Object`) armazena os valores de seus campos no vetor `std::vector<Value> f`.
  - Ao manipular campos de instâncias diretamente no código C++, o acesso deve ser `inst->f[field->index]`, e não `inst->fields`.
- **Nomes Reais de Bytecode vs Descompilação CFR para Reflexão (`VM::findMethod`, `VM::findField`):**
  - O descompilador CFR desambigua métodos sobrecarregados e campos gerando nomes sintéticos (ex.: `void_a()`, `bg_a()`, `var_int_a`, `var_bd_a`).
  - No interpretador da VM C++17, os nomes registrados no Constant Pool são os identificadores reais de bytecode (ex.: `a:()V`, `a:()Lbg;`, `a:I`, `a:Lbd;`).
  - Ao invocar métodos de classes do jogo via C++ nativo, deve-se sempre consultar a saída do `javap` para utilizar o nome e descritor canônicos, evitando falhas silenciosas de busca.
- **Reload de Saves Restaurados em Tempo Real sem Reiniciar o Jogo:**
  - Além de limpar o cache estático `XFile.store:Ljava/util/Hashtable;`, é mandatório chamar o método de instância `u.k:()V` na instância estática `u.a:Lu;`.
  - Esse método re-escaneia todos os slots do disco (`XF48409..11.rms`), decodifica os novos bytes e atualiza `u.b:B` (contagem de saves existentes).
  - Em seguida, chamando `bg.a:()V` e `bg.a:()Lbg;`, a tela de título é recriada com o botão "Continuar" ativo e apontando para os dados recém-restaurados.
- **Intercepção de `bw.a:(Ljavax/microedition/lcdui/Graphics;)V` para Badge de Versão:**
  - A classe `bw.class` renderiza o fundo do título e o texto original `"V.1.0.2"`.
  - Registrando um hook nativo em `VM::registerNatives` para `bw.a:(Ljavax/microedition/lcdui/Graphics;)V`, é possível reutilizar a própria rotina de renderização e invocar `bk.a:(Ljavax/microedition/lcdui/Graphics;II[BII)V` para desenhar `"v0.2.2"` centralizado abaixo de `"V.1.0.2"` em tom azul celeste (`0x80C0FF`), mantendo 100% da fidelidade estética dos bitmaps J2ME.
- **Acesso a Elementos de `hl::Array` na VM C++:**
  - Na estrutura `hl::Array : Object` (`src/vm/vm.h`), os dados brutos são mantidos em `std::vector<uint8_t> data`.
  - Para arrays de referências (`type == 'L'`), o acesso aos ponteiros de objetos deve ser feito exclusivamente através do método `arr->refs()`, que retorna `Object**` (`reinterpret_cast<Object**>(data.data())`), por exemplo: `arr->refs()[index]`.
- **Mapeamento de Botões Físicos no Nintendo Switch (SDL2/libnx):**
  - No hardware do Nintendo Switch, os botões Joy-Con frontais seguem a disposição da Nintendo (Norte=X, Sul=B, Leste=A, Oeste=Y).
  - O backend SDL2 do libnx segue os nomes lógicos do layout Xbox para suas constantes:
    - O botão físico **X** (topo) emite `SDL_CONTROLLER_BUTTON_Y`.
    - O botão físico **Y** (esquerda) emite `SDL_CONTROLLER_BUTTON_X`.
  - Ao tratar eventos diretos `SDL_CONTROLLERBUTTONDOWN` para interfaces e modais, é essencial condicionar `#ifdef __SWITCH__` para que a ação do botão X (Restaurar) responda a `SDL_CONTROLLER_BUTTON_Y` e o botão Y (Desconectar) responda a `SDL_CONTROLLER_BUTTON_X`.
- **Fluxo Limpo de Recarregamento In-Game de Saves sem Telas de Pausa:**
  - O método `bd.a:()V` não é um reinicializador, mas sim a rotina de interrupção/pausa do MIDlet (`resumeApp`), que define `bd.q = true`. Quando `q == true`, `bd.paint` bloqueia o jogo com a mensagem `"Pressione qualquer tecla para continuar"` (`as.var_e_a.a(39)`).
  - Ao restaurar dados na nuvem durante o jogo:
    1. Nunca chamar `bd.a:()V` e garantir `bd.q = 0`.
    2. Fechar menus in-game com `ck.a:(Z)V`.
    3. Rescanear com `u.k:()V` e chamar `u.a:(I)V` com argumento `1`. O motor executa o caso 9 (`u.r()`), descompactando o RMS diretamente na sessão ativa e executando o fade-in nativo `bd.var_bd_a.a((byte)2, false)`.
    4. O jogador volta direto para o gameplay no ponto do save, sem passar por telas de título ou cliques estranhos.

## Sessão 8 (Arquitetura de Textos do HL2, Multi-idiomas e Troca a Quente)
- **Comparação Arquitetural de Textos (HL1 vs HL2):**
  - No *Heroes Lore 1 (Wind of Soltia)*, todos os textos do jogo residiam em um único arquivo binário monolítico (`lang.en-GB`), compactado em formato de bit-stream variável (BabbleText com árvore/ponteiros de bits de 0 a 4500).
  - No *Heroes Lore 2 (The Knight of Frozen Sea)*, a Hands-On Mobile redesenhou totalmente o subsistema de localização, dividindo os textos em três estruturas modulares de tamanho pré-fixado:
    1. **Textos de Sistema, UI, Quests e Habilidades (`reference/extracted/t/*.tdf`):** 19 arquivos binários com 834 strings no total (`com.tdf`, `gm.tdf`, `q.tdf`, `sk0..2.tdf`, `help.tdf`, `hero.tdf`, `itmtp.tdf`, `shop.tdf`, `rf.tdf`, `bm.tdf`, `bsk.tdf`, `bsm.tdf`, `ed.tdf`, etc.). Formato: byte 0 = contagem de strings $N$; a seguir, para cada string, 2 bytes de comprimento em big-endian seguidos de bytes de texto UTF-8.
    2. **Itens e Equipamentos (`reference/extracted/itm/*`):** 34 arquivos com 578 itens no total. Registros com 4 bytes de atributos seguidos por byte de tamanho de nome, bytes do nome, byte de tamanho de descrição e bytes da descrição.
    3. **Nomes de Região e Diálogos de NPCs (`reference/extracted/m/m/*.m`):** 111 mapas com 1.430 diálogos de NPC no total. O cabeçalho armazena o nome da região (byte de tamanho + texto) e a seção de eventos armazena a matriz sequencial de falas (byte de contagem + bytes de tamanho e texto por fala).
- **Renderizador de Fontes (`bk.java`):**
  - Utiliza fonte bitmap de 12px com tabela de larguras para ASCII 32..126 (`/ftd/eng12w`).
  - Caracteres com o bit mais significativo ligado (`& 0x80 != 0`) eram reservados para sílabas Hangul coreanas (EUC-KR de 2 bytes). Por essa razão, textos ocidentais (inglês e português) operam com máxima fidelidade e clareza visual utilizando a faixa padrão ASCII / transliteração limpa sem caracteres corrompidos.
  - Caracteres especiais atuam como códigos de formatação de cores e quebras de linha:
    - `@` (0xFFFFFF branco)
    - `|` (0xFFFF00 amarelo)
    - `$` (1630207 azul)
    - `{` / `}` (0xFF9F3F laranja / 14597755)
    - `'` (65280 verde)
    - `;` (quebra de linha)
- **Troca a Quente de Idioma em Tempo Real sem Recarregar Mapa:**
  - A troca de idioma intercepta `Platform::readAsset` redirecionando para `assets/lang/<idioma>/`.
  - Ao alterar o idioma nas opções, `Platform::reloadLanguage(vm)` atualiza:
    1. Os vetores de strings de todas as instâncias ativas de `class e` (`as.var_e_*`, `ck.var_e_*`, etc.).
    2. O array estático `ah.var_java_lang_Object_arr_d` com os diálogos traduzidos do mapa ativo (`u.h`).
    3. O banner de nome de mapa em `u.var_ah_a.i`.
    4. Os nomes e descrições dos itens ativos no inventário (`cp.class`).
    5. O menu de configurações é redesenhado de imediato com os novos textos traduzidos.

## Sessão 9 (Correção da Interceptação de Assets, Tradução Completa de Quests e Diálogos, Localização dos Menus)
- **Causa Raiz da Não-Localização de Diálogos e Missões:**
  - No motor Java do HL2, `Class.getResourceAsStream(path)` em `natives.cpp` prefixa o caminho com `vm.dataDir` (ex: `"reference/extracted/m/m/00.m"` ou `"reference/extracted/t/q.tdf"`).
  - Em `Platform::readAsset`, a verificação de localização checava `clean.rfind("t/", 0) == 0`, o que falhava porque `clean` começava com `"reference/extracted/"`. Com isso, o jogo caía diretamente nos arquivos em inglês originais no disco.
  - **Solução:** Normalização completa de `relTarget` removendo os prefixos `reference/extracted/`, `extracted/` e `assets/` antes de verificar as rotas localizáveis (`t/`, `itm/`, `m/m/`).
- **Tradução em Lote de Alto Desempenho para Textos do Jogo:**
  - O HL2 possui 1.969 textos únicos entre diálogos de mapa, missões de `q.tdf` e textos de sistema.
  - Criado o script `tools/run_fast_translation.py`, que agrupa até 20 textos por requisição com o separador `\n@@@\n`, reduzindo as requisições HTTP de ~2.000 para apenas 99 lotes.
  - Todas as 255 linhas de missões de `q.tdf` e todos os 1.430 diálogos de NPC nos 111 mapas foram traduzidos mantendo intactos os caracteres especiais de cores (`@`, `|`, `$`, `{`, `}`) e padronizados em ASCII limpo compatível com a fonte bitmap original.
- **Localização Dinâmica dos Menus Personalizados:**
  - As opções adicionais de recompilação (5..9) em `l_draw_native` agora consultam dinamicamente `Platform::getCurrentLanguage()`, alternando automaticamente entre:
    - `Idioma: PT-BR / English` (com valores `PT-BR` ou `English`)
    - `Tela: Auto / 3:4 / 16:9` (ou `Aspect`)
    - `Nuvem: Google` (ou `Cloud`)
    - `Atualizar: Checar` (ou `Update: Check`)
- **Compatibilidade com Nintendo Switch:**
  - Adicionado fallback explícito para `romfs:/lang/...` e `romfs:/assets/lang/...` em `Platform::readAsset` sob a diretiva `#ifdef __SWITCH__`, garantindo que o executável NRO carregue os textos localizados embutidos diretamente no RomFS.

## Sessão 10 (Build Windows Nativo, Sistema de Log Contínuo, Rastreamento de Pilha Java e Crash Handlers)
- **Diagnóstico da Investigação de Crash no Combate (Mapa 04.m):**
  - O jogador relatou fechamento instantâneo do jogo ao atacar no mapa `04.m` (porão do Wolfgang, após seguir o NPC que prepara uma emboscada).
  - No código decompilado, no mapa da cidade (`00.m`), `ah.var_boolean_a` permanece `false`, fazendo `u.c((byte)0)` retornar imediatamente (ataque nunca é acionado). No mapa `04.m`, `by12 > 0` (existem inimigos), o que define `ah.var_boolean_a = true`. Portanto, ao pressionar tecla 5 / botão de ação, é a primeira vez em toda a sessão de jogo que `u.c((byte)0)` é efetivamente executado.
  - A cadeia de execução de combate envolve: `u.c((byte)0)` -> `var_b_a.boolean_c(by2)` -> `u.d((byte)3, ...)` -> `u.d()` -> `b.h()` -> `b.boolean_a()` -> `ce.boolean_a()` -> `ce.boolean_h()` -> `b.c(BBI)Z` -> `b.a(ag, ...)` -> `ag.a(...)` -> `bd.var_bd_a.a(this, false)` -> `Image.createImage(...)` / `getGraphics()` / `bd.hlzTextWidth(...)` / `ak.a((byte)4)`.
- **Implementação do Sistema de Logging Contínuo (`heroes_lore_2.log`):**
  - Anteriormente, o arquivo de log só era aberto sob `#ifdef __SWITCH__`. No Windows e Linux, saídas para stdout/stderr eram perdidas caso o aplicativo fosse executado desanexado do console.
  - Adicionada abertura de `heroes_lore_2.log` no `main.cpp` com modo `_IONBF` (flush imediato a cada `boot_log` / `printf`), garantindo persistência mesmo se o processo for finalizado abruptamente pelo sistema operacional.
- **Rastreamento Dinâmico de Pilha de Chamadas Java (`CallFrame` na VM):**
  - Adicionado `struct CallFrame { Method* m; int pc; };` e `std::vector<CallFrame> callStack;` em `ThreadCtx`.
  - No `VM::invoke()`, um RAII `FrameGuard` empilha `{m, 0}` na entrada e desempilha na saída.
  - No interpretador de bytecode (`interp.cpp`), a cada instrução executada em `exec()`, `tctx->callStack.back().pc = curpc;` mantém o bytecode PC perfeitamente atualizado em tempo real.
  - Implementada a função `VM::dumpStackTrace()`, que formata e registra no log e no terminal a sequência completa de métodos chamados (ex: `at rpg/u.c:(B)V (pc=42)`), identificando com precisão onde qualquer exceção ou erro fatal ocorre.
- **Handlers Nativos de Exceção de Hardware (Windows SEH + POSIX Signals):**
  - No Windows: `SetUnhandledExceptionFilter(windowsCrashHandler)` intercepta Access Violations (0xC0000005) e falhas nativas, despejando código de exceção, endereço de memória faltoso, thread ativa e a pilha Java correspondente diretamente em `heroes_lore_2.log`, seguido de um diálogo nativo `MessageBoxA`.
  - No Linux/Android: `sigaction` para `SIGSEGV`, `SIGABRT`, `SIGFPE`, `SIGILL` despeja a pilha ativa e aciona `abort()`.
- **Intercepção de Exceções de Input no SDL:**
  - Funções `sendKeyPressed` e `sendKeyReleased` em `platform_sdl.cpp` interceptam qualquer `JavaThrow` ou `std::exception` disparada durante `keyPressed` / `keyReleased` (em vez de engoli-la silenciosamente), gravando o tipo de erro, mensagem e o stack trace Java completo.
- **Build Windows:**
  - Executável `build/heroes_lore_2.exe` compilado com sucesso com todas as DLLs e assets. Criado o script `run_windows.bat` na raiz para execução rápida com duplo clique.
- **Causa Raiz do Crash no Combate e Resolução Definitiva:**
  - O log capturou com 100% de precisão: `[FATAL ERROR] método não encontrado: java/lang/Math.max:(II)I` disparado em `bd.a(Lag;Z)V (pc=52)`.
  - A classe `bd` gerencia a interface do jogo (HUD) e, ao entrar em combate ou mirar em um inimigo pela primeira vez, o método `bd.a(ag, boolean)` calcula a largura do banner do alvo: `Math.min(Math.max(bd.hlzTextWidth(...) + 16, 66), bw.g - 20)`.
  - `Math.abs:(I)I` e `Math.min:(II)I` já estavam registrados em `natives.cpp`, mas `Math.max:(II)I` nunca havia sido registrado na VM, causando erro fatal no primeiro golpe desferido no jogo inteiro.
  - Implementado `Math_max` e registrado `java/lang/Math.max:(II)I` em `src/vm/natives.cpp`. Recompilação validada com sucesso.

## Sessão 11 (Sistema de Menu Secreto de Trapaças, God Mode, SP Infinito, Ouro e Ranking de Honra)
- **Engenharia Reversa dos Atributos de Combate do Jogador:**
  - O jogador em `u.a` (instância de `b.class`) armazena:
    - `b.a` (int): HP atual.
    - `b.d` (int): HP máximo.
    - `b.b` (int): SP atual.
    - `b.e` (int): SP máximo.
    - `b.c` (int): EXP atual.
    - `b.f` (int): EXP necessária para o próximo nível.
    - `b.b` (byte): Patente militar / Honor Rank (0 a 14).
    - `u.f` (int, estático): Ouro do jogador.
    - `u.g` (int, estático): Pontos de Honra (criptografados com XOR 0xA1F084DE no save RMS).
- **Mapeamento das Patentes de Honra (`hero.tdf`):**
  - O jogo original requeria conexão online aos servidores da SK Telecom coreana (`211.239.150.70:30000`) para subir de patente via Batalhas em Rede ("Network Battles"). Como os servidores não existem mais, o rank permanecia travado em Recruta (Trainee, 0).
  - Todas as 15 patentes originais foram extraídas e mapeadas: 0: Recruta (Trainee), 1: Mercenário, 2: Infantaria Leve, 3: Cavalaria Leve, 4: Cabo, 5: Centurião, 6: Escudeiro, 7: Cavaleiro Júnior, 8: Cavaleiro Pleno, 9: Membro da Ordem, 10: Capitão da Ordem, 11: Guarda Real, 12: Capitão da Guarda Real, 13: Comandante, 14: Comandante Supremo (Supreme Commander).
  - Ao alterar a patente, o método `b.n:()V` é acionado para recalcular os bônus de combate e permitir o uso sem penalidades de qualquer arma rara que exija alto Honor Rank.
- **Implementação do Modal de Cheats (`src/platform/cheats.h` e `cheats.cpp`):**
  - Criado o componente nativo `Cheats` no mesmo padrão arquitetural de `CloudSave` e `Updater`:
    - `God Mode`: Trava o HP no máximo a cada frame durante o loop do jogo.
    - `SP Infinito`: Trava o SP no máximo a cada frame.
    - `Adicionar Ouro (+100.000 G)`: Incrementa `u.f` diretamente.
    - `Patente / Rank de Honra`: Seletor interativo `< [Patente] >` permitindo escolher qualquer uma das 15 patentes.
    - Suporte completo a gamepad, teclado e toques na tela (touch).
- **Integração no Menu de Configurações (`l.class` em `natives.cpp`):**
  - O menu de opções foi expandido para 11 itens (0..10), posicionando a opção `Cheats: Abrir` exatamente abaixo de `Atualizar: Checar`.
  - Calibradas as coordenadas e altura da janela modal in-game (`boxH = 224`, `startY = bw_j - 88`) para acomodar com precisão e elegância visual os 11 itens na tela.
- **Diagnóstico e Correção da Sessão 11 (b.n e Barras de HP/SP):**
  - **Fatal Error `invoke chamado sem ThreadCtx ativo no método: b.n`:**
    - Acontecia porque `Cheats::setRank` tentava invocar `vm->invoke(mBn, ...)` diretamente a partir do processador de eventos/toques SDL, onde `tctx` estava nulo fora do ciclo de thread Java ativo.
    - Análise do bytecode de `b.java:686-745` demonstrou que `b.n:()V` apenas recalcula bônus de equipamentos (armas/armaduras), não sendo necessário para a patente. A alteração direta de `player.b:B` (0..14) e de `u.g:I` (pontos de honra) aplica o rank de forma imediata e 100% segura sem invocar bytecode fora de contexto.
  - **Correção Definitiva de God Mode e SP Infinito:**
    - O HUD do jogo (`bd.java:506-519`) condiciona a renderização gráfica das barras aos sinalizadores booleanos `bd.d:Z` (vida) e `bd.e:Z` (mana). Sem ativá-los, a interface visual permanecia desenhando a barra com o valor reduzido.
    - Foram criados métodos nativos em `src/vm/natives.cpp` interceptando `b.b:(I)V` (dano/cura do herói) e `b.a:(I)V` (consumo/recuperação de SP). Quando ativados, qualquer dano ou custo recebido é neutralizado instantaneamente, mantendo os valores no máximo e disparando `bd.d = true` e `bd.e = true`.
    - No loop principal (`src/main.cpp`), `Cheats::update(&vm)` agora é sincronizado antes e depois do ciclo de renderização gráfica `paint`, garantindo consistência total e barras 100% cheias ininterruptamente.

## Sessão 12 (Cheat de Zero Cooldown e Seleção de Patente para Telas Touch / Celular na v0.2.12)
- **Engenharia Reversa dos Timers de Cooldown (`u.var_int_arr_a` / `u.a:[I]`):**
  - O jogo original gerencia a recarga de todas as habilidades e itens através do array estático `u.a:[I]` de 4 inteiros na classe `u`.
  - No bytecode:
    - `-1` significa "habilidade pronta para conjuração".
    - Valores `> 0` indicam a quantidade de ticks restantes de recarga.
    - `bd.java:204`: `if (u.var_int_arr_a[n2] > 0) return;` bloqueia o acionamento caso o slot esteja em cooldown.
    - `bd.java:614`: O HUD desenha uma sobreposição sombreada circular se `u.var_int_arr_a[slot] > 0`.
    - `u.java:441`: `u.a(int slot, boolean isSkill)` atribui a contagem de recarga logo após a conjuração.
  - Com o cheat `Zero Cooldown` ativado:
    - `Cheats::update(&vm)` força todos os 4 slots do array para `-1` em tempo real a cada frame.
    - O jogador pode disparar qualquer habilidade repetidamente sem nenhum atraso e sem nenhuma sombra de recarga no HUD.
- **Interface Touch Otimizada para Celular na Seleção de Patente:**
  - Em dispositivos móveis (Android) e consoles portáteis em modo touch, o jogador não dispõe de setas direcionais físicas no modal de cheats.
  - Para resolver a usabilidade touch:
    - Criados botões gráficos dedicados e estilizados `[ < ]` e `[ > ]` com bordas e fundo destacados na linha de patente.
    - Hitboxes de toque generosas (Action 10 e Action 11) garantem acionamento imediato e preciso mesmo com o polegar em qualquer tamanho de tela.
    - Tocar em qualquer outro ponto da linha da patente (Action 4) avança ciclicamente para a próxima patente e aplica na hora.
    - Cada alteração é gravada imediatamente no personagem (`player.b:B` e `u.g:I`) e exibe banner de feedback com o nome nobre da patente em português ou inglês.

## Sessão 13 (Correção Cirúrgica de Alinhamento e Proporções do Menu de Cheats na v0.2.13)
- **Causa Raiz do Desalinhamento e Sobreposição de Texto:**
  - O método `Platform::getTextWidth(str, charW, stepX)` trata `charW` como o tamanho de fonte `fontSize` quando o renderizador TTF está ativo.
  - No código de renderização do modal, a largura de todos os textos estava sendo consultada passando `(int)(fontSize * 0.58f)` (resquício de fontes bitmap legadas).
  - Como resultado, a largura computada de strings como "Comandante Supremo" dava apenas ~58% do tamanho real desenhado na tela, fazendo o botão `[ > ]` ser desenhado no meio da palavra ("Comandante Su > mo") e desalinhando todas as tags `[ DESATIVADO ]`, `[ EXECUTAR ]` e `[ SAIR ]` pela margem direita.
- **Novo Layout e Alinhamento Preciso:**
  - Todas as chamadas a `getTextWidth` passaram a enviar diretamente o `fontSize` real de renderização.
  - Implementada uma âncora de margem direita fixa (`rightAnchor = modalX + padX + rowW - 14 * scaleFactor`) para todas as opções, garantindo que o caractere de fechamento `]` termine rigorosamente na mesma coluna de pixels.
  - O seletor de patentes foi redesenhado em um componente elegante de 3 seções:
    - Botão `[ < ]` estilizado com borda metálica e fundo escuro.
    - Caixinha central fixa (180px) com o nome da patente perfeitamente centralizado, impedindo qualquer colisão de texto.
    - Botão `[ > ]` alinhado à direita no mesmo pixel limite das demais opções.
  - Proporções harmônicas de escala (`scaleFactor = std::clamp(refDim / 720.0f, 0.85f, 1.25f)`) evitando que a janela fique excessivamente grande em telas verticais de smartphones e mantendo o padrão refinado no Nintendo Switch e PC.

## Sessão 14 (Adoção do Padrão Responsivo de CloudSave no Menu de Cheats na v0.2.14)
- **Diagnóstico da Escala Reduzida em Smartphones:**
  - Em telas móveis verticais de alta resolução (ex: 1080x2400 portrait), um fator de escala travado em 1.25x fazia a janela modal ocupar apenas ~30% da largura útil da tela e ter fontes muito pequenas (~18px), tornando a leitura desconfortável e as áreas de toque minúsculas para o polegar.
- **Implementação do Padrão CloudSave:**
  - Foi adotada a mesma fórmula dinâmica consolidada em `CloudSave::drawModal`:
    - `isPortrait = (winH > winW)` e detecção de mobile (`#if defined(__ANDROID__)`).
    - Em portrait móvel: largura adaptativa preenchendo **93% da largura útil da tela** (`winW * 0.93f`), deixando margem lateral simétrica e limpa de 3.5%.
    - `scaleFactor` dinâmico: `(refDim / 720.0f) * 1.15f` em mobile (gerando ~1.725f em telas 1080p), elevando a tipografia para títulos em ~38px, itens em ~28px e tags em ~26px.
    - Altura de linha generosa no mobile (`rowH = 52 * scaleFactor` = ~90px) e botões de toque com `42 * scaleFactor` de largura, oferecendo áreas de clique confortáveis para o dedo.
    - Posicionamento vertical inteligente (`modalY = winH * 0.16f`) sobrepondo a janela perfeitamente sobre a tela de jogo sem cobrir o Gamepad virtual posicionado na metade inferior.
  - No Nintendo Switch e PC (Landscape 16:9), todas as proporções aprovadas foram preservadas rigorosamente intactas (`scaleFactor = 1.0f`, `modalW = 590px`, `rowH = 44px`).
  - Acabamento visual aprimorado com Sombra Projetada e Moldura Interna em Ouro Nobre (Soltia Theme), mantendo identidade visual uniforme entre o Cloud Save e o Menu de Cheats.

## Sessão 15 (Otimização Ergonômica do Layout Vertical Mobile/Switch na v0.2.15)
- **Problema de Oclusão do HUD e Alcance das Mãos no Modo Retrato:**
  - Anteriormente, os botões `MENU` e `MAPA` ficavam no topo extremo da tela, forçando a área do jogo a começar mais abaixo (`gameY = ~250px`).
  - Como consequência, a base da tela do jogo descia a ponto do HUD de combate original (vida, mana e ícones de habilidades ativas) ser invadido e coberto pelos botões virtuais `3 (SKILL)` e `9 (SKILL)`.
  - Além disso, no smartphone em pé, o jogador precisava retirar a mão da posição de empunhadura para tocar no topo da tela para abrir o menu ou mapa.
- **Novo Posicionamento Estratégico (Simulação do Usuário Validada):**
  - A tela do jogo foi elevada para o topo da janela (`gameY = winH * 0.015f`), desobstruindo integralmente o HUD de combate. Nenhum botão virtual fica mais sobreposto à área de jogo.
  - Os botões `[ MENU ]` e `[ MAPA ]` foram transferidos para a zona inferior esquerda, posicionados lado a lado imediatamente acima do D-Pad direcional (`sysY = dpadTop - pillH/2 - 0.035*winW`).
  - Na linha horizontal logo abaixo do jogo, formou-se um alinhamento harmonioso: `[ MENU ]` e `[ MAPA ]` à esquerda, e `( 3 SKILL )` e `( 9 SKILL )` à direita.
  - Acesso instantâneo e ergonômico a todas as funções com o polegar esquerdo sem alterar nomes, cores ou o arco de ação favorito dos botões de combate.

## Sessão 16 (Detecção Automática do Modo Dock no Nintendo Switch na v0.2.16)
- **Desafio do Modo Dock (TV) no Nintendo Switch:**
  - Quando o console era conectado ao dock na TV, o jogo mantinha na tela da televisão os botões virtuais touchscreen (D-Pad, botões de ação e os botões utilitários de ocultar/olho e rotação de tela), poluindo a imagem 1080p da TV sem nenhuma necessidade, já que na TV o jogador utiliza Joy-Cons ou Pro Controller.
- **Detecção em Tempo Real via Horizon OS / libnx:**
  - Implementada a função `isSwitchDocked()` consultando `appletGetOperationMode() == AppletOperationMode_Console` da biblioteca `libnx`.
  - Se `mode == AppletOperationMode_Console`:
    - `calculateLayout()` zera e limpa completamente `layout.buttons` e `layout.dpadR = 0`.
    - `drawGamepad()` retorna imediatamente sem desenhar nenhum elemento virtual de toque.
    - Se o jogador estava com rotação de tela ativa (TATE vertical/Flip Grip no modo portátil), a saída na TV muda dinamicamente para Paisagem 16:9 tradicional em 1080p, evitando imagem de lado na televisão.
    - A transição é detectada automaticamente com notificação discreta OSD: `"Modo TV (Dock): Controles virtuais desativados"`.
  - Ao remover o console do dock (`AppletOperationMode_Handheld`):
    - Todos os controles virtuais e a orientação prévia de tela do modo portátil são restaurados instantânea e perfeitamente: `"Modo Portatil: Controles virtuais restaurados"`.

## Sessão 17 (Correção da Renderização de Modais no Modo Vertical do Switch na v0.2.17)
- **Diagnóstico da Janela Invisível no Modo Retrato (TATE):**
  - No Nintendo Switch em modo vertical (`s_screenRotation != 0`), a cena é composta inicialmente em uma textura intermediária `s_rotateTarget` de 720x1280 e depois projetada e rotacionada em 90° ou 270° na tela física.
  - No entanto, a rotina de renderização dos diálogos modais (`Cheats::drawModal`, `CloudSave::drawModal` e `Updater::drawModal`) estava posicionada exclusivamente no final da função `Platform::present()`, após o retorno antecipado (`return`) do bloco de rotação.
  - Consequentemente, ao abrir o Menu de Cheats ou o Cloud Save no modo vertical, o modal tornava-se ativo e capturava os eventos de entrada, mas nunca era desenhado em `s_rotateTarget`. O jogador enxergava a imagem estática de jogo e parecia "travado", destravando apenas ao apertar 'B' (que fechava o modal invisível) ou mudando para modo paisagem (onde a rotina normal desenhava o modal).
- **Resolução:**
  - Adicionadas as chamadas de renderização de `Updater::drawModal`, `CloudSave::drawModal` e `Cheats::drawModal` diretamente dentro do bloco de composição de `s_rotateTarget` (passando o viewport 720x1280).
  - Dessa forma, os modais adaptam-se com perfeição ao modo portrait, recebem todos os toques e navegação via botões físicos (D-Pad, A, B) e são rotacionados na orientação correta da tela física do Switch.

## Sessão 18 (Atualização do Ícone HD 1024x1024 Multiplataforma na v0.2.18)
- **Integração do Ícone de Alta Fidelidade no Projeto:**
  - O arquivo mestre de 1024x1024 pixels foi movido definitivamente para `assets/heroes_lore_2_icon_1024.png`, garantindo persistência no controle de versão.
  - O utilitário `tools/generate_app_icons.py` foi atualizado para gerar automaticamente todos os formatos requeridos pelo ecossistema:
    - **Nintendo Switch:** `switch/icon.jpg` em 256x256 JPEG (qualidade 95%) embutido no `.nro` pelo `Makefile.switch`.
    - **Linux & Steam Deck:** `dist_linux/heroes_lore_2.png` em 256x256 PNG para AppImage e desktop shortcut.
    - **Android:** Pacote completo de `mipmap-mdpi`, `hdpi`, `xhdpi`, `xxhdpi` e `xxxhdpi` com versões padrão quadrada e redonda (`ic_launcher_round.png` gerada via máscara elíptica com supersampling 4x).
    - **Windows:** Geração de `src/platform/heroes_lore_2.ico` contendo todas as resoluções de 16x16 até 256x256 e arquivo `heroes_lore_2.rc` integrado ao `CMakeLists.txt` via `windres`, permitindo exibição nativa do ícone no Windows Explorer.
    - **Desktop Runtime (SDL2):** Geração de `assets/ui/app_icon.rgba` (128x128 RGBA com cabeçalho de 8 bytes) carregado dinamicamente via `SDL_SetWindowIcon()` para exibir o ícone oficial na barra de títulos e barra de tarefas do Windows e Linux.

## Sessão 19 (Suporte Experimental ao Idioma Chinês — Fonte CJK e Renderizador UTF-8)

- **Por que chinês não é apenas mais um pacote de idioma:**
  - O renderizador de texto do HL2 (`bk.class`) usa a fonte bitmap ASCII `eng12` (12px, 95 glifos, tabela de larguras `eng12w`). Bytes com o bit mais significativo ligado são interpretados como pares EUC-KR e compostos a partir dos jamo coreanos em `/ftd/kor` + `/ftd/table`.
  - Textos em UTF-8 (3 bytes por ideograma) caem nesse caminho coreano e são renderizados como lixo. As traduções PT-BR/EN existentes funcionam porque são forçadas a ASCII puro.
  - O TTF de UI (`assets/fonts/ui_font.ttf`, Inter) não possui glifos CJK, e o atlas do `stb_truetype` em `platform_sdl.cpp` cobre apenas os codepoints 32..255.
- **Fonte escolhida (licenciamento):**
  - O Zpix foi descartado: apesar do visual 12px ideal, é uma fonte paga/proprietária da SolidZORO (o README proíbe redistribuição/modificação sem licença).
  - Adotado o **Ark Pixel Font 12px** (`assets/fonts/ark-pixel-12px-proportional-zh_hans.ttf`), licença **OFL 1.1** (`assets/fonts/LICENSE-OFL-ARK-PIXEL.txt`), com cobertura para chinês simplificado e latin.
- **Arquitetura do renderizador CJK (`src/midp/cjk_font.*`):**
  - Hooks nativos de `bk` registrados em `natives.cpp` apenas quando `Platform::getCurrentLanguage() == "zh"`:
    - `bk.a:(Ljavax/microedition/lcdui/Graphics;IIII[BIII)V` (desenho central; os wrappers do JAR continuam chamando este método);
    - `bk.a:([B)I`, `bk.a:([BI)I`, `bk.a:([BII)I`, `bk.a:([BIII)I` (largura, contagem de linhas, avanço da máquina de escrever e tamanho de página).
  - Nos demais idiomas os hooks executam o bytecode original via o novo `VM::invokeRaw(Method*, ...)` (em `interp.cpp`), que ignora `Method::native` — zero regressão para PT-BR/EN.
  - Métricas: fonte rasterizada com `stb_truetype`, glyph cache por codepoint, threshold de alpha em 128 para manter o aspecto pixel-art 1-bit, linha de 14px (mesmo valor do `bk` original).
  - **Grid pixel-perfect (correção de nitidez):** a Ark Pixel tem `unitsPerEm=1200`, mas `ascent - descent = 1600`. Usar `stbtt_ScaleForPixelHeight(12)` comprimia o em para ~9px e borrava os ideogramas. A correção usa `stbtt_ScaleForMappingEmToPixels(12)` (em exatamente 12px) e deriva a baseline da caixa do glifo `中` (`baseline = -y0 = 10px`), alinhando o topo do ideograma ao topo da linha.
  - O desenho respeita `clipX/Y/W/H` e `transX/Y` do `GraphicsObj`, códigos de cor (`@ | $ { } '`, incluindo apóstrofo literal e o caso "SUPPORT") e quebra de linha por `;`.
  - O parâmetro `n7` do método central (trecho invisível do efeito máquina de escrever, usado em `ae.class`) é reproduzido medindo o prefixo sem desenhar.
- **Idioma e persistência:**
  - Ciclo no menu de configurações: PT-BR → English → 中文 → PT-BR (`nextLanguage`/`prevLanguage` em `platform_sdl.cpp`).
  - `hl_settings.ini` grava `language=zh`; `readAsset` já redireciona `t/`, `itm/` e `m/m/` para `assets/lang/zh/...`, com fallback para o inglês original.
  - O OSD usa fonte bitmap ASCII, então a mensagem de troca de idioma exibe "Language: Chinese" em vez de "中文".
- **Pacote de amostra (`tools/build_zh_pack.py`):**
  - Traduz integralmente `t/com.tdf` (menus de título/configurações), `t/gm.tdf` (menus de sistema) e `t/hero.tdf` (classes/patentes/atributos), além dos 7 diálogos de `m/m/00.m` (mapa inicial, exercitando quebra de linha e máquina de escrever).
  - Arquivos não traduzidos continuam caindo no inglês (fallback), permitindo expandir a tradução incrementalmente.
  - Diferente de `tools/build_translations.py` (PT-BR), o gerador zh **não** aplica `clean_ascii`: grava UTF-8 e usa o comprimento em bytes nos prefixos de 2 bytes do formato TDF.
- **Limitações conhecidas da amostra:**
  - Textos gerados por código nativo (modais de Cheats/Cloud/Updater e OSD) continuam em PT/EN/ASCII; a fonte TTF dos modais só cobre 32..255.
  - O alinhamento de telas densas (status, lojas) pode precisar de ajustes finos, pois as larguras CJK diferem das larguras da fonte bitmap original.

## Sessão 20 (Pontuação chinesa nos pacotes zh e caches de build copiados)

- **Pontuação ASCII nas traduções zh:** a tradução automática (NLLB/Bing) devolvia `, . ? ! : ( )` colados a ideogramas (ex.: `现在,让我们谈谈商业.`). Em chinês usa-se a pontuação full-width. A fonte Ark Pixel cobre todos os glifos (`，。？！：；、……（）`), então basta trocar os caracteres.
- **Correção:** `tools/zh_punctuation.py` normaliza apenas strings que contêm ideogramas e preserva os códigos de controle (`@ | $ { } ' ;`). Regras: `...` vira `……`; `1,000`, `3.5`, `v1.2`, `12:30` e domínios ficam em ASCII; listas numéricas `1,3,7` viram `1、3、7`; vírgula solta após `@`/`;` e espaços colados à pontuação são removidos.
- **Segurança do formato:** ITM e mapas gravam o comprimento em 1 byte. Como `，` ocupa 3 bytes em UTF-8 (contra 1 do ASCII), a rotina recusa qualquer string que passe de 255 bytes e mantém o original. O script também verifica que a sequência de códigos de controle não mudou.
- **Pipeline:** `translate_string` em `tools/run_zh_full_translation.py` passa pelo normalizador, então uma regeneração completa não reintroduz a pontuação ASCII. Os pacotes em `assets/lang/zh` e `android/app/src/main/assets/lang/zh` foram atualizados (163 arquivos cada).
- **Build copiado de outro caminho:** `build/CMakeCache.txt` e `android/app/.cxx` apontavam para `D:/downloads/...`. O CMake/AGP falha com "source directory does not appear to contain CMakeLists.txt". Solução: apagar esses caches gerados e reconfigurar. Não reutilizar build copiado entre diretórios.
- **JDK do Gradle:** `JAVA_HOME` do ambiente aponta para JDK 8, insuficiente para Gradle 8.1.1 / AGP. Usar JDK 17 (`D:/android_build_deps/jdk-17.0.21.1+2`).
- **Nomes de inimigos e chefes em inglês no pacote zh:** os nomes ficam em `reference/extracted/enm/enm` (102 registros lidos por `as.a("/enm/enm", i)` e `ay.a`), e `readAsset` só redirecionava `t/`, `itm/` e `m/m/`. Agora `enm/enm` também é localizável. `tools/build_zh_enemies.py` gera `assets/lang/zh/enm/enm` (e a cópia Android) validando cada nome original. Cada registro tem prefixo BE de 2 bytes; ao mudar o comprimento do nome, o prefixo é recalculado. `ay.a` lê os campos em sequência, então o novo tamanho é seguro. Pt/en não têm o arquivo e continuam usando o original.

## Sessão 21 (Armazém local substituindo a rede — src/midp/local_net.cpp)

- **Por que a rede do HL2 não funcionava:** `af.a:(String,String,ZZ)B` abre `socket://...` via `Connector.open`, que no port lança `IOException`. O armazém de rede (15 slots, `u.var_ci_c`) falhava em silêncio.
- **Pontos de interceptação (shared: vale para Windows/Android/Switch):**
  - `af.a:(Ljava/lang/String;Ljava/lang/String;ZZ)B` → conexão local (marca `af.a:Z`, devolve 48).
  - `af.a:([B)Z` → envio: responde aos comandos 2, 5, 10, 11, 17, 19, 20 e ignora 1 e 6.
  - `j.run:()V` → leitor de socket, vira no-op.
  - As respostas entram na fila com `af.a:([B)V`, consumida por `r.void_c` → `r.boolean_a`.
- **Formato de resposta:** `[op][status][X][n][len,blob]*n`. O `X` é um byte ignorado pelo cliente. Para 11 (retirar) status 0 = sucesso; para 19 (guardar) status != 0 = sucesso. Isso é o oposto, por isso o módulo mantém os dois casos como no original.
- **Persistência:** `<rms>/heroes_warehouse.bin` (`Platform::getRmsDir`, que no Android aponta para o armazenamento interno). Formato: `[n][len,blob]*n`.
- **Pendências (verificar em jogo):**
  - O armazém é global e não por slot de save; `u.var_ci_c` continua salvo por slot. Pode haver divergência entre o que o cliente exibe e o que o arquivo guarda.
  - Em 19 com `r.e < 0` (movimentação interna) só confirmo, sem alterar a lista. Semântica não confirmada.
  - A capacidade de 15 não é imposta (aceita e avisa no log), para não perder item já removido do inventário pelo cliente.
  - Comando 20 (não relacionado ao armazém) responde falha.
  - Após 5 minutos ociosos o `r.void_c` fecha a sessão; a próxima abertura reconecta localmente.
- **Como depurar:** o log `heroes_lore_2.log` registra `[LocalNet] ...` em cada operação (retirar, guardar, movimentação interna, comando desconhecido).

## Sessão 23 — NPE ao abrir personagem no armazém de rede

- Sintoma: no armazém de rede a lista de personagens aparecia, mas o botão de confirmar em um personagem lançava `NullPointerException` em `bd.keyPressed(53)`, repetidamente.
- Diagnóstico: `VM::throwNew` agora registra a pilha no momento do NPE (`[NPE] lancada em`), porque a pilha já está vazia quando o `keyPressed` captura a exceção. A pilha era `af.a()[B` ← `cl.a()` ← `cl.<init>` ← `ca.a(BB)V` ← `ca.a(II)Z` ← `g.b(II)Z` ← `bg.a(II)Z` ← `bd.origKeyPressed0`.
- Causa: `af.byte_arr_a()` (obfuscado como `af.a()[B`) chama `System.getProperty("m.CARRIER").toUpperCase()`. A VM devolvia `null` para todas as propriedades `m.*`.
- Correção (`src/vm/natives.cpp`, `System_getProperty`): valores de aparelho emulados. `m.CARRIER=SKT`, `m.VENDER=SAMSUNG`, `m.MODEL=0` (não é "56", então usa `m.MIN`), `m.MIN=0000000000`, `m.SK_VM=10` (pula o ramo PPP/XBrowser de `af.a`). Propriedades usadas pelo jogo: somente as listadas acima (todas em `af.java`).
- Pendente: confirmar no jogo que o armazém abre o personagem após esta mudança.

## Sessão 24 — Crash de acesso à memória ao abrir o armazém de rede

- Sintoma: `0xC0000005` em `c.a()V` (pc=12), com pilha `r.run` → `r.b` → `c.<init>` → `c.a()`.
- Causa: `java/lang/Thread` tem fábrica `K_THREAD` e era alocado como `ThreadObj`, que não tinha o vetor `f` de campos. A subclasse do jogo `c extends Thread` herda `K_THREAD` (`vm.cpp`, linha de `factory = super->factory`), então o `putfield` em `c.var_long_a` escrevia em `Instance::f` de um objeto que não era `Instance`.
- Correção: `ThreadObj` passa a herdar de `Instance` (`vm.h`) e `newObject` inicializa `f` com `nInst` slots (`vm.cpp`). O `trace` chama `Instance::trace` para não perder referências de campos.
- Pendente: as outras fábricas especiais (`K_STRING`, `K_VECTOR`, `K_HASH` etc.) têm o mesmo risco se o jogo criar uma subclasse delas; ainda não encontrado caso real.

## Sessão 25 — Armazém de rede: duplicação ao guardar, lotação e AIOOBE na mensagem

- Duplicação: o cliente remove o item do inventário ao enviar o op 19. Na resposta, `r.java` case 19 faz `if (n3 != 0)` e então **devolve** o item ao inventário (`var_ci_a.a(var_cp_a, f)`). Ou seja, status != 0 é **falha**. Nosso servidor respondia 1 (sucesso), e o item ficava nos dois lugares. Agora: sucesso = 0; falha = != 0.
- Lotação: `u.java` cria o armazém com `new ci(15)`. Antes o servidor aceitava itens além de 15 com aviso no log. Agora, com 15 itens, responde falha (19 com status 1 e a lista), e o cliente devolve o item ao inventário.
- AIOOBE a cada quadro em `az.a(II)V` (pc=122): o op 5 vem logo após o op 6 e `r.java` case 5 cria `new az(texto)`. Com texto vazio, `az.a()` monta um vetor de posições vazio e `void_a` lê o índice 0. Agora o op 5 responde um texto não vazio ("Armazem local.").
- Observação: `[5][by4][int n][texto]` usa inteiro big-endian (`f.int_a`).

## Sessão 26 — Armazém de rede: as três categorias e o protocolo do ouro

- O menu da sessão de rede (`cl`) tem três opções: **ouro** (op 17 → tela `aa`), **itens** (op 10 → tela `a`) e **cartas** (`at` com `u.var_ci_c`). São essas as "três categorias" da rede.
- Ouro NÃO usa o protocolo de itens (op 19/11). Protocolo próprio (r.java):
  - op 17: resposta `[17][int32 saldo]` (sem byte de status).
  - op 20: cliente envia `[20][int32 delta]`; delta > 0 = guardar, delta < 0 = retirar. Resposta `[20][status][int32 saldo]`.
  - O cliente já aplica o delta no ouro do personagem (`u.g(-var_int_d)`) antes de enviar; em falha (status != 0) ele devolve (`u.var_int_f += var_int_d`).
  - Limite do jogo para ouro: 999999999 (`u.var_int_f`).
  - Inteiros do protocolo são big-endian (`f.a(int)`).
- Causa do "ouro consumido e não devolvido": o servidor local respondia `[17][0,0,0,0]` e `[20][0][0,0,0,0]`, ou seja, saldo sempre 0 — o ouro guardado entrava numa conta virtual zerada.
- Correção (`src/midp/local_net.cpp`): saldo persistido em `rms/heroes_gold.bin`; op 17 devolve o saldo; op 20 valida (retirada > saldo ou guardar além do limite = falha) e devolve o novo saldo.

## Sessão 27 — Ouro da rede funcionando e NPE ao encerrar a sessão

- Teste confirmado: guardar 1 + 1, retirar 1 → saldo 1; saldo persistido em `rms/heroes_gold.bin` sobrevive ao reinício; guardar 11 → saldo 12. Log: `[LocalNet] ouro: consulta/guardar/retirar`.
- NPE ao sair da sessão: `cl` sai com ESC → `r.d()` → `r.e()` zera `r.var_e_a` e `ck.var_e_a` (textos de `/t/nt` e `/t/gm`) → a thread da sessão termina em `r.run()`, que sempre chama `this.b((byte)10)`; o case 10 pega `var_e_a.a(2,3,4)` e cai em NPE. É uma condição de corrida do código original (a thread não sabe que a sessão já foi limpa).
- Correção (`src/midp/local_net.cpp`, native `r.b:(B)V`): quando by2 == 10 e `r.var_e_a == null`, apenas marca `r.var_byte_d = -1` e retorna (a sessão já acabou; não há aviso a mostrar). Nos demais casos executa o bytecode original via `invokeRaw`.
- Observação: `af.boolean_a()` já foi chamado em `r.d()` antes de `r.e()`, então pular o case 10 não deixa a conexão aberta.

## Sessão 28 — Glifos ausentes na fonte CJK (药 aparecia como ?)

- Sintoma: 药水 aparecia como "?水" no jogo em zh.
- Causa: o texto estava correto (UTF-8 `e8 8d af`), mas a fonte Ark Pixel 12px não tinha 35 ideogramas usados nas traduções (药 U+836F, 势, 即, 跃, 奖, 徽, 恐, 悠, 惑, 愈, 慈, 慨, 憾, 搬, 摇, 施, 旋, 既, 概, 毁, 热, 然, 瞬, 筑, 紧, 纵, 缘, 聪, 警, 谣, 贸, 窿, 雀, 餐).
- Correção: substituída pela **Fusion Pixel 12px proportional zh_hans** (TakWolf/fusion-pixel-font, OFL 1.1, release 2026.11.10), que cobre o GB2312 completo (38.213 glifos; todos os 1.556 codepoints usados nas traduções estão presentes, exceto U+C0000 que é lixo de decodificação binária).
- Compatibilidade: mesmas métricas da Ark Pixel (upem 1200, ascent 1300, descent -300, `中` bbox (0,-100,1100,1000), baseline derivada = 10px), então `cjk_font.cpp` não precisou de ajustes de escala. Arquivo: `assets/fonts/fusion-pixel-12px-proportional-zh_hans.ttf` (7,3 MB vs 5,3 MB da anterior).
- Licenças: `assets/fonts/LICENSE-OFL-FUSION-PIXEL.txt` (OFL 1.1; a Fusion Pixel agrega Ark Pixel, Cubic 11 e Galmuri, todas OFL). A licença da Ark Pixel foi mantida.
- Cópias atualizadas: `assets/fonts/` e `android/app/src/main/assets/fonts/`; `src/midp/cjk_font.cpp` aponta para o novo nome.

## Sessão 29 — Renomear "网络仓库" e remover avisos modais da rede

- Texto: na versão zh, "网络仓库" virou "本地仓库" em `t/com.tdf` id 4 (menu principal) e `t/gm.tdf` id 60 (título da sessão de rede). Mesmo tamanho em bytes; pacotes `assets/lang/zh` e `android/app/src/main/assets/lang/zh` atualizados. Base para o pt/en continua "Rede/Armazém de rede" (não alterado).
- Avisos modais: `r.a:(BI)V` mostra bx com mensagem de `/t/nt` e agenda a próxima requisição. No armazém local não há espera de rede, então msgs 0 ("Connecting to server..."), 5 ("Processing on server..."), 6 ("Updating character...") e 9 ("Server processing complete!") agora só atualizam `r.var_byte_c=2`/`r.var_byte_d=by2` sem criar o bx (hook `r.a:(BI)V` em local_net.cpp).
- `r.a:(I)V` (void_a(int)): sucesso (msg 9) é dispensado (só `r.var_byte_d=-1`); falhas 17/20 continuam mostrando o aviso.
- O aviso de desconexão (`r.a:(BI[[B)V` com msgs 2/3/4) continua aparecendo quando a conexão cai de fato.

## Sessão 30 — Remover caixa de login e tela de notificação

- Caixa "Authenticating user...": `r.boolean_b()` case 2 (login) cria o bx direto em `r.b` (`((g)this).b = new bx(this, var_e_a.a(1), true)`), sem passar por `a(byte,int)`, então o hook da sessão 29 não a alcançava. Correção: em `Af_send`, ao ver op 2, zera `r.var_r_a.b` (campo herdado de `g`, `b:Lg;`) — o login é instantâneo e a caixa não é exibida (o bx fica sem referência e o GC coleta).
- Tela "Notice" (az): era a resposta ao op 5 (aviso pós-login). Agora o op 5 não é respondido: a tela não é criada e não há mais o AIOOBE de antes (texto vazio). O fluxo do cliente não depende dessa resposta (nenhum estado pendente).
- Aviso de falha (msg 17/20) e aviso de queda de conexão continuam; os avisos de conexão/processamento (0/5/6/9) seguem dispensados (sessão 29).
- Correção do travamento em "验证用户": o bx modal, ao ser confirmado, chama `r.b(0)` e o bytecode faz `var_byte_c = 0` (pronto). Ao dispensar os avisos, a sessão 29/30 deixava `var_byte_c = 2` ("em processamento"), e com esse estado `r.boolean_a` engole todas as teclas da sessão — o menu ficava travado. Agora `R_netDialog` grava `var_byte_c = 0` e `var_byte_d = by2` (equivalente a "bx confirmado"), mantendo o agendamento da próxima requisição.

## Sessão 31 — Painel de status em chinês e nomes de bestas (b.bdf)

- Sintomas (zh): o painel de status mostrava `STR/AGI/VIT/WIL/INT` e `HP/SP/EXP/ATK/DEF/CRITICAL/DODGE` em inglês; o menu do Beast Keeper mostrava `Kid`/`Demon` em vez de 幼崽/恶魔.
- Causa 1 (status): esses rótulos não vêm de nenhum `.tdf`. `bp.a(II)V` desenha as imagens `as.c`..`as.j`, carregadas de `/img/glb_0.mpd` (bitmaps de 7px de altura). `hero.tdf` 19..23 e `itmtp.tdf` 42..49 até têm STR/VIT/etc., mas o `bp` não os usa — por isso traduzir o tdf não mudava nada. A fonte CJK é desenhada em grade de 12px, que não cabe nas linhas de 7px do painel original.
- Correção 1: em `src/vm/natives.cpp`, hooks nativos de `bp.a:(II)V` (desenho) e `bp.b:(II)V` (retrato). Em `zh`, o painel é redesenhado numa janela maior (220x160; o original é 190x117), com 状态, 等级/经验, 生命/技能, 攻击/防御, 暴击/闪避 e 力量/敏捷/体力/意志/智力 em 12px. Nome/classe/título (as.f), retrato (`b.a(III)V`) e interação de distribuição de pontos continuam iguais. Fora de `zh`, `invokeRaw` executa o bytecode original.
- Campos do jogador (classe `b`, nomes ofuscados): EXP = `c:I`/`f:I`, HP = `a:I`/`d:I`, SP = `b:I`/`e:I`; atributos `short`: `e`=STR, `f`=VIT, `g`=AGI, `h`=WIL, `i`=INT; array base `b:[S`; pontos livres `a:S`; nível `a:B`. Cuidado: `a` aparece como `a:B`, `a:I` e `a:S` — o mapa de campos distingue pelo descritor.
- Causa 2 (bestas): `cm` desenha `cg.i`, que `cg.a(int,boolean)` lê de `/b/b.bdf`. Formato: 13 bytes de cabeçalho, 35 shorts de IDs (13..82), 35 shorts de offsets de nome (83..152) e registros `[len][nome][7 bytes de atributos][4 IDs de skill]`.
- Correção 2: `tools/build_zh_beasts.py` gera `assets/lang/zh/b/b.bdf` (e a cópia em `android/app/src/main/assets/`) trocando apenas os nomes (UTF-8) e recalculando a tabela de offsets; o restante do arquivo é preservado byte a byte. `Platform::readAsset` agora também redireciona `b/b.bdf` para o pacote do idioma.
- O painel de detalhes da besta (`bm`) foi mantido 100% original: `EVOLUTION`/`LV`/`EXP` também são bitmaps de 7px, mas o usuário optou por mantê-los em inglês (são curtos e legíveis). Nenhum hook de `bm` foi registrado.
- Ferramentas de desenvolvimento: `main.cpp` ganhou `HL_SHOT_FRAMES="f1,f2,..."` (substitui a lista fixa de capturas) e `HL_NO_AUTOFIRE` (desliga o script FIRE embutido), permitindo roteiros com `HL_KEYSCRIPT` para navegar até os menus e validar as telas.

## Sessão 32 — Remoção das opções de rede e do sistema de cartas

- Objetivo: o servidor original (211.239.150.70:30000) não existe mais; as opções "Network Battle", "Send a Gift" e "Go to Game Zone" do menu título e o sistema de cartas (que só funcionava online) não têm uso single-player. Removidos sem alterar o bytecode.
- Menu título (`bg`, 9 itens de `t/com.tdf`): é uma seleção de uma linha só (`h` 0..8, `g.c(byte)` circula por `this.i`). Hook `bg.a:(II)Z`: se o FIRE chega com `h` em 5..7, ignora; depois de cada tecla, se `h` cair em 5..7, corrige para 8 (avançando) ou 4 (voltando). Resultado: 新游戏 → 设置 → 帮助 → 本地仓库 → 退出游戏 (6 opções efetivas, sem as três de rede).
- Menu in-game (`ck`, 8 itens de `t/gm.tdf`: normais 5..12, destaque 13..20): o item "CARD" é o índice 6 e abria `at` (cartas). Hook `ck.a:(II)Z` pula o índice 6 (DOWN → 7/SYSTEM, UP → 5/QUEST; FIRE com `h==6` é ignorado). Hook `ck.a:(II)V`: após o desenho original, pinta a área do menu (80x96 em `bw.i-40, bw.j-48`) com a cor da janela e redesenha os 7 itens restantes centralizados (7x12 = 84px dentro dos 96px, começando em `base+6`), usando `gm.tdf[5+orig]`/`[13+orig]` e barra preta por linha. O menu exibe 状态/物品/装备/技能/野兽/任务/系统 sem linha vazia.
- Rede local (`cl`): o menu tem 3 itens (ouro/itens/cartas) e o número vem do campo `i:B` herdado de `g` (usado por `g.a(Graphics;IIIIZ)` e por `g.c(byte)`). Hook `cl.<init>:(Lg;)V`: chama o construtor original e depois grava `i=2`; a categoria de cartas (case 2, `new at`) fica inacessível e só 金币/物品 aparecem.
- Drops de carta: no fim do combate `ag` chama `ah.a:(BBBB)V` com tipo 34 (`v`, Spell Card). Hook `ah.a:(BBBB)V` descarta quando `args[3] == 34`; todos os outros drops seguem o bytecode original.
- `u.var_ci_c` (`ci(15)`, armazém de cartas) e o formato do save continuam intactos para compatibilidade com saves antigos; apenas as entradas (menu/掉落/rede) foram removidas.
- Verificado com HL_KEYSCRIPT: menu título circula 新游戏→设置→帮助→本地仓库→退出游戏; menu in-game sem a linha CARD (7 itens); menu 本地仓库 com 2 itens (金币/物品).

## Sessão 33 — Remoção do idioma português (pt-BR)

- Objetivo: remover o pacote de tradução PT-BR e a opção de idioma português das configurações; restam apenas English e 中文.
- Recursos: `assets/lang/pt_br/` e `android/app/src/main/assets/lang/pt_br/` removidos (também as cópias em `build/`, `build_shot/` e `romfs/`). `Platform::readAsset` agora redireciona `t/`, `itm/`, `m/m/`, `enm/enm` e `b/b.bdf` apenas para `lang/en` ou `lang/zh`; arquivos ausentes no pacote caem no recurso original em inglês.
- `platform_sdl.cpp`: idioma padrão `en`; `hl_settings.ini` aceita apenas `en`/`zh` (valores antigos `pt`/`pt_br` caem no padrão); `nextLanguage`/`prevLanguage` alternam English ↔ 中文; `getLanguageDisplayName` não tem mais PT-BR.
- Textos nativos: `cheats.cpp` (mensagens, títulos, 15 patentes) e o menu de configurações em `natives.cpp` perderam os ramos `isPt` (agora usam inglês; zh continua com os rótulos em chinês no menu nativo).
- Cloud Save (`cloud_save.cpp`) e OTA (`updater.cpp`) mantêm a tabela multilingue interna [pt,en,it,es], mas o índice padrão passou a ser a coluna inglesa (1): antes `zh` caía na coluna 0 (português) e os modais nativos apareciam em PT mesmo com o jogo em chinês. Italiano/espanhol continuam indexados (2/3), sem opção no menu.
- Verificado no jogo: sem `hl_settings.ini` a interface inicia em inglês; Settings → Language mostra "English", alterna para "中文" e grava `language=zh`; não existe mais PT-BR no ciclo.

## Sessão 34 — Inventário e bolsa de materiais com 9x7 = 63 slots

- Objetivo: expandir de 7x4 (28) para 9x7 (63) os dois contêineres `u.var_ci_a` (inventário) e `u.var_ci_b` (bolsa de materiais), ambos `ci`.
- Capacidade: `ci(28)` define `ci.b` (byte). `ensureInventorySizes(VM&)` (natives.cpp, chamado pelo laço principal em main.cpp) lê `u.a:Lci;`/`u.b:Lci;` e grava `ci.b:B = 63` todo frame (a classe u pode não existir nos primeiros frames, então a checagem é contínua). O save de `ci` serializa apenas o tamanho do Vector (+ itens), nunca a capacidade, então saves antigos (≤28 itens) continuam carregando normalmente.
- Navegação: o construtor original é `super(g2,(byte)28,(byte)4,(byte)7)` → `g.i=28, g.k=4(linhas), g.j=7(colunas)`. Hook `bf.<init>:(Lg;Lci;Z)V` chama o construtor original e grava i=63, j=9, k=7. `g.d(byte)` (UP/DOWN) anda `j` casas e `g.c(byte)` (LEFT/RIGHT) anda 1, então a grade 9x7 funciona sem mais mudanças.
- Desenho: hook `bf.a:(II)V`. A janela original é fixa em 190x117; redesenhada em 190x170 com `y0 = n3 - 26` para ficar centrada. Grade 9x7: células 14x14 a cada 15px, começando em `(n2-7, y0+30)` (grade de 134px centralizada na janela de 190px). A faixa de categoria (134px) e a barra inferior (agora com os 190px da janela, antes 217px vazava para fora) alinham com a grade. Título = `ck.var_e_a[ck.var_byte_a + 5]`; faixa superior: inventário (var_boolean_a=true) usa `com.tdf[20]` (金币) e mostra o valor em `u.f:I` via `g.c(Graphics;III)V`; bolsa (false) usa `gm.tdf[57]` (材料袋). Ícones por `bd.a:(IIB)V` (tipo 23 desenhado como 29), quantidade por `f.a:(Graphics;IIIII)V`, marca vermelha quando o item é `p` com `p.f:B > -1`, e a descrição inferior pelo método original `g.a:(Graphics;IILcp;ZZZ)V`. Cursor em `bf.b:(II)V` usa `h/9` e `h%9`.
- A classe `bf` é compartilhada por inventário e bolsa de materiais (a bolsa abre com `new bf(this, u.var_ci_b, false)` ao usar o item tipo 29), então um único par de hooks cobre os dois painéis.
- Removido um `bf_draw_native` antigo herdado do Heroes Lore 1 (render do menu título de Wind of Soltia, não registrado e marcado `[[maybe_unused]]`) que colidia com o novo símbolo.
- Verificado em jogo (zh): painel ampliado com grade 9x7, título 物品, faixa 金币 + valor, informações na barra inferior e cursor/navegação corretos.

## Sessão 35 — Conteúdo dos livros de receita na bolsa de materiais

- Dados: os livros de receita são o tipo 23 (classe `s`). Cada `s` guarda o produto em `a:B` (tipo) e `b:B` (id) e até três materiais em `i:[B`/`l:[B` (pares tipo/id; 255,255 = vazio). O preço/descrição vêm de `/itm/23`; a descrição original apenas lista os nomes dos materiais.
- UI: a janela de `bf` passou de 190x170 para **190x224** (`y0 = n3 - 56`), mantendo a grade 9x7 (células 14x14 a cada 15px, `n2-7 .. n2+141`). O rodapé (58px) agora tem quatro linhas: nome do livro (amarelo), "产物：<produto> 攻击/防御 N" (verde), e "材料：" com até dois materiais por linha e a quantidade possuída (ex.: 钢铁 0/1). Itens comuns continuam usando o desenho original `g.a:(Graphics;IILcp;ZZZ)V`.
- Metadados: `bfItemMeta` cria o `cp` do produto/material via `cp.a:(BBZZ)Lcp;` (uma vez por tipo/id, cache `s_itemMeta`), lê o nome de `cp.j:[B`, o ataque de `cf.a:()S` (armas 0..4) ou a defesa de `am.a:()I` (armaduras 5,6,8,9,10). A quantidade possuída é somada percorrendo o Vector do `ci` atual (campo `c:I`).
- Requisitos do produto (confirmado no bytecode): **nível mínimo = `p.a:B`** (o `g.a` de detalhes desenha `itmtp[39]` = "LV" e depois `p2.a`); **posto/mérito = `am.k`** (`hero.tdf[4+k]`); e **classe = `am.o`** — em `co.a(II)V`, quando `am.o > 0` a armadura é restrita: classe 1 (Cavaleiro) veste direto, classe 0 (Berserker) só com `b.byte_b(13) > 0`, classe 2 (Ladino) recebe a mensagem de recusa; `am.o == 0` é universal. O livro de receita tem o mesmo nome do produto, então o rodapé não repete o nome: `攻击 N  等级要求 L` (verde) e `职业：骑士/通用  军衔：<posto>` (laranja), seguido dos materiais. Layout final: janela 190x240 (`y0 = n3 - 64`), linhas em y0+168 (nome), +182 (ATK/DEF + nível), +196 (classe + posto), +210/+224 (materiais).
- **Save**: `s` não sobrescreve `byte_arr_a()`/`a(byte[],int)` (caminho de save), então `a/b/i/l` não são persistidos — um livro carregado de save chega à UI com produto/materiais zerados (por isso "não aparece" ou mostra dados errados). Correção: `bfRecipeData(recipeId)` reconstrói a receita lendo `/itm/23` de novo (`cp.a:(BBZZ)Lcp;`) a partir de `cp.h:B` e cacheia por id; a UI usa esse cache em vez dos campos da instância. Validado forçando o estado pós-save (campos extras zerados) no debug grant.
- Debug: em builds `HL_DEV_SCREENSHOTS`, `HL_DEBUG_RECIPE=1` injeta o livro #0 na bolsa de materiais no frame 1000 (`debugGrantRecipe`) e zera os campos extras do `s` para simular um item carregado de save.

## Sessão 36 — Detalhes do livro de receita: origem dos materiais

- Objetivo: ao abrir "查看详情" (painel `aq`), não repetir a lista de materiais; mostrar de onde cada material vem — monstros que soltam e/ou loja.
- Dados: `ay.var_ay_arr_a` só é preenchido durante o combate (`ah` carrega `/enm/enm` sob demanda), então não serve fora da batalha. A solução é ler `/enm/enm` direto (`Platform::readAsset`, já localizado em zh): cada registro é `[2B len]["1.03"][1B nameLen][nome]...`; depois do nome há 33 bytes de atributos/modelo e o contador de drops em `38+nameLen`, seguido de `5 bytes/entrada` (tipo, subMin, subMax, nívelMin(2B)). Casamos `tipo` (29→23) e `subMin <= id <= subMax`.
- A loja é verificada em `/itm/forshop`: registros `[1B len][tipo][id][dados...]`, avanço `1+len`.
- UI: hook `aq.a:(II)V`. Para livros de receita (tipo 23), o painel mantém a janela original (`g.void_a`, 190x117) e desenha o nome (amarelo) + até 3 linhas de materiais. Cada linha é desenhada em segmentos coloridos: material (branco) + `掉落：` (cinza-azulado 0x9FB0C8) + monstros (verde 0x80FF80, separados por vírgula) + `·商店` (laranja 0xFFB060). A largura é medida por segmento com `CjkFont::measureWidth`; nomes de monstros são cortados antes de 178px, mas o marcador `·商店` é sempre preservado. Sem drops/loja: `无掉落资料` (cinza). Outros itens continuam com o `aq` original.
- Cache: `s_matSources` por `(tipo<<8)|id`; monstros limitados a 2 por material (cabe na linha). Verificado em zh: 刀刃 (帝国法师兵 ·商店), 钢铁 (月熊,老旧自动人偶), 抛光粉 (帝国士兵 ·商店).

## Sessão 37 — "黑暗杀手的剑" adicionada à loja (receita órfã)

- Sintoma: a receita 新月弯刀 (#11) exige 黑暗杀手的剑 (tipo 2 id 12) e 纷争之链 (11,9); a primeira não tinha nenhuma origem no jogo.
- Diagnóstico: confirmado nos dados originais (enm/forshop/itm 23/mapas) — nenhum monstro solta o id 12, a loja não o vende, nenhuma receita o produz e não há evento de mapa. Não é problema de tradução: `enm` e `itm/23` zh são idênticos ao original byte a byte.
- Correção: entrada de loja adicionada em `reference/extracted/itm/forshop` e na cópia Android (`android/app/src/main/assets/itm/forshop`). Formato de entrada: `[1B len][tipo][id][dados do item (mesmo blob de /itm/{tipo})]`; foi anexado `len=60, tipo=2, id=12` + os 58 bytes de `/itm/02` id 12. `k.java` lê o preço/nome de `/itm/02` (f.int_b é **little-endian**), então o item aparece na categoria de espadas com o preço original.
- Atributos originais (mantidos): ataque 70, nível 46, posto 新兵 (am.k=0), classe 通用 (o=0), preço 30270.
- Verificação: no painel `aq` da receita, a linha do material passa a mostrar `·商店`; teste com injeção dev do livro #11. As linhas de materiais quebram automaticamente quando passam de 178px (medido por CjkFont::measureWidth), usando até duas linhas com recuo alinhado. A contagem possuída na bolsa soma inventário + bolsa (`bfOwnedCountAll`), pois a arma comprada vai para `var_ci_a` enquanto o livro fica em `var_ci_b` (antes mostrava 0/1 mesmo possuindo o item).

## Sessão 38 — HUD do mapa reformulada (barras, skills, poção, sem touros)

- HUD original (`bd.d:()V`): bloco de 120x26 centralizado em `(bw.g-120)>>1, bw.h-26`. Barras de HP/SP de apenas 41x3 (`n4+17`/`n4+62`, `n5+2`), poção 12x12 em `n4+96, n5+9`, quatro slots de skill 12x12 em `n4+8+22*i, n5+9`, EXP de 118x2 em `n4+1, n5+24` e o fundo `bd.b:(II)V` desenhava dois "touros" escuros (imagens `as.Image_arr_n[0]/[1]/[4]`) nas laterais.
- Correção: `bd.b:(II)V` virou um nativo vazio (remove touros e faixas) e `bd.d:()V` executa o bytecode original (avisos, alvo, contadores) e em seguida repinta o rodapé: faixa preta de 44px de altura (`top = sh-44`), bloco **centralizado** de até 380px (`hudW = min(sw-16, 380)`, `blockX = (sw-hudW)>>1`), barras de 12px de altura com moldura e realce de 1px — HP **vermelha** (0xE03A3A, trilho 0x2A0E0E), SP azul (0x3E86FF, trilho 0x121A2E) e EXP violeta (0x8A6AE0, trilho 0x141024), em `top+2/+16/+30`. Em telas 16:9 (568) sobram ~94px de cada lado — exatamente onde ficam os controles virtuais do Android; em 240x320 o bloco ocupa 224px.
- Valores nas barras: `hudBarValue` desenha `atual/máx pct%` alinhado à direita dentro de cada barra, com sombra preta de 1px e texto branco; a fonte é a Fusion Pixel 12px via `bpText`/`CjkFont::draw` (tinta de ~7px em y+3..y+9), o que cabe nos 12px da barra. `pct = cur*100/max` (truncado; max 0 → 0%).
- Slots: quatro caixas 20x20 com 5px de espaçamento (`rightX = blockX + hudW - 123`) e uma caixa de poção. Os ícones continuam vindo do bytecode `bd.d:(BII)V` em `(bx+4, slotY+4)` (ícone 12x12 + overlay de cooldown). O método original também desenha a tecla em fonte 4px em `(n2-5, n3+2)`; o nativo apaga esse dígito (preenche a borda esquerda com preto + cor da caixa, redesenha o `drawRect`) e desenha a etiqueta grande embaixo via `f.a(Graphics;IIIII)V` com alinhamento HCENTER. Teclas: **1, 3, 7, 9** (bytecode `keyPressed`: 49/51/55/57) e **0** para a poção (48) — os mesmos rótulos dos botões virtuais do Android em `platform_sdl.cpp`. A poção usa `ci.a:()Lcp;` + `bd.a:(IIB)V`, com a contagem (`cp.c:I`) à direita quando > 1.
- Dica de troca: ao lado do "0" da poção é desenhado um badge "#" 5x5 (`hudHashGlyph`) com o mesmo fundo roxo-escuro 0x3F1F3F e glifo branco dos dígitos de `f.a`; # é a tecla que troca a poção (`keyPressed` 35 → `ci.void_b()`). O par "# 0" sob o slot indica trocar/usar. Como `f.a` termina restaurando o clip para `sh-26`, é preciso `setClip(0,0,sw,sh)` antes de desenhar o badge na parte inferior da faixa.
- **Ícones de skill sumindo**: `bd.d:(BII)V` só desenha o ícone quando `u.var_int_arr_a[slot] >= 0` ou quando `bd.var_boolean_a` está setado; skill "pronta" usa cooldown **-1** (confirmado em runtime: `u.var_byte_arr_j = {1,-1,-1,-1}`, `u.var_int_arr_a = {-1,-1,-1,-1}`), então o ícone só aparecia nos quadros de redesenho total e era apagado pela nossa faixa repintada a cada frame. Durante o cooldown (`n4 > 0`) ele era desenhado sempre — por isso "só aparecia no cooldown". Correção: `hudForceRedraw()` liga `bd.a:Z` (var_boolean_a) antes de executar o bytecode original e **novamente antes do nosso laço de slots**, pois o próprio `bd.d:()V` zera a flag no final. Assim os quatro slots recebem o ícone todo frame.
- Moldura: `drawRect(blockX-6, top+1, hudW+12, 44)` em 0x4A6480 envolve barras e slots; a faixa passou a 46px (`top = sh-46`) e as barras ficam em `top+3/+17/+31` para caber com 1px de folga no topo e 2px embaixo.
- Cuidado de clip: `bd.d(BII)V` termina com `c()`, que restaura o clip para `(0,0,bd.a,bd.b)` = altura `sh-26`. O nativo precisa chamar `setClip(0,0,sw,sh)` depois de cada invocação gráfica (`bd.d`, `bd.a`, `f.a`) antes de desenhar as bordas/etiquetas na parte inferior da faixa.
- Avisos preservados: o original desenha o texto de item/ouro obtido (`bd.b:Ljavax/microedition/lcdui/Image;`, contador `n:I`) entre `h-42` e `h-26`, e os ícones piscantes de HP/SP (`as.g:[Ljavax/microedition/lcdui/Image;`) acima da HUD antiga. Como a faixa nova é mais alta, ambos passariam a ficar cobertos; o nativo captura a flag `h:Z` antes do bytecode (supressão de um quadro na troca de mensagem) e redesenha a imagem do aviso logo acima da faixa (`top-2-height`, âncora 17) e os ícones piscantes em `top-2` (âncora 36) quando o contador `bd.b:B` está entre 1 e 4 e `b.a:S`/`b.b:S` são positivos.
- Verificado com build_shot (`HL_SHOT_FRAMES=640,800`, script FIRE): bloco centrado e emoldurado, barras vermelha/azul/violeta de 243x12 com "156/156 100%", "72/72 100%" e "0/80 0%" dentro, ícone da skill 1 visível no slot (skills 3/7/9 vazias nesse save), etiquetas 1/3/7/9 e o par "# 0" no slot de poção, sem os touros. A janela do jogo perde 20px na base (a área de mundo útil continua `bw.h-26`), aceitável para a HUD maior.

## Sessão 39 — Menu in-game ampliado (texto 2x suave)

- Objetivo: o menu aberto no mapa (状态/物品/装备/技能/野兽/任务/系统, aberto pelo MENU/-7 convertido para 8) usava a janela original de 120x117 com linhas de 12px — pequeno para leitura. Agora é um painel grande com texto em 24px.
- Primeira versão: ampliação inteira do pixel font 12px (`CjkFont::measureWidthScaled`/`drawScaled` + `putGlyphScaled`, cada pixel vira bloco 2×2). O usuário achou o estilo pixel muito evidente/"não suave", então a versão final usa uma fonte vetorial.
- Fonte suave: `tools/build_smooth_font.py` instancia o Noto Sans SC variável (OFL; `NotoSansSC-VF.ttf` do Windows) em wght=400, faz subset com os caracteres de `assets/lang/zh` + literais UTF-8 de `src/` (2015 caracteres) e gera `assets/fonts/NotoSansSC-Regular-subset.ttf` (~628 KB), espelhado em `android/app/src/main/assets/fonts/`; a licença OFL foi adicionada em `LICENSE-OFL-NOTO-SANS.txt`.
- Renderizador: `CjkFont::smoothAvailable/measureSmoothWidth/drawSmooth` carregam o subset via stb_truetype, cacheiam glifos por (tamanho,codepoint), alinham o topo do 中 à linha (baseline próprio por tamanho) e fazem **alpha blending** no framebuffer (bordas anti-aliased). `smoothAvailable()` falso → fallback para `drawScaled` 2x. O texto pequeno do jogo continua no pixel font de 12px.
- Desenho: `ck.a:(II)V` continua executando o bytecode original (a janela antiga fica totalmente coberta) e então desenha um painel centralizado. Largura = maior rótulo medido em 24px + 48 (mín. 170, máx. 300); altura = 7 linhas × 26 + bandas preta de 8px em cima/embaixo + 4px de folga = 202. Cores da janela original: corpo 6970180, linhas laterais 10193521, divisórias 4009755, bandas pretas. Cada linha é uma faixa preta de 24px (2px de respiro); texto centralizado, branco no item selecionado e cinza 0xB0B0B0 nos demais. O item CARD (índice 6) segue oculto — 7 itens: 0..5 e 7.
- Verificado com build_shot: roteiro FIRE para entrar no jogo + tecla 8 no frame 750 abre o menu; painel 170x202 centrado em 568x320, texto 状态/物品/... suave em 24px (log `[CjkFont] NotoSansSC (vetorial, anti-aliased) carregado`), item selecionado branco.
- Tentativa revertida: aplicar a mesma fonte suave em 12px nas janelas de status (`bp`), inventário/bolsa (`bf`) e receita (`aq`) deixou o texto pequeno borrado/desagradável; a pedido, essas janelas voltaram ao pixel font de 12px (`bpText`/`aqText`/`bk5`/`bk6` originais) e somente o menu in-game usa `drawSmooth`. O asset `NotoSansSC-Regular-subset.ttf` e o renderizador permanecem no projeto para usos em tamanhos grandes.

## Sessão 40 — Caixa de alvo do inimigo (canto superior direito) ampliada

- Original: `bd.a(ag,boolean)` cria uma imagem de 28px de altura (largura `min(max(nome+16,66), bw.g-20)`) com nome em 12px, ícone, nível e uma barra de HP de apenas 2px; `bd.d:()V` desenha o preenchimento em `(n3+29, n2+20)` com largura `28*(hp-1)/max-1`. Pequeno e difícil de ler durante o combate.
- Nova: em `bd.d:()V`, depois do bytecode original, se `bd.a:Lag;` (`var_ag_a`) está setado e `ag.s:B` (estado, herdado de `bb`) != 7, desenha uma caixa própria no canto superior direito, cobrindo a antiga: fundo preto, moldura 0x4A6480, nome em **16px** com a fonte suave (`CjkFont::drawSmooth`, fallback pixel 12px), nível `Lv N` em 12px à direita, ponto 6x6 com a cor do elemento (paleta estática `bd.a:[I` indexada por `ay.f:B`) e barra de HP de **12px** (moldura/realce/track escuro) com `atual/máx pct%` desenhado dentro com sombra.
- Layout: `W = max(200, 8 + nome(16px) + 8 + nível(12px) + 8)`, também `>=` largura da caixa antiga (`bd.a:Ljavax/microedition/lcdui/Image;`) + 4 para cobri-la, limitada a `sw-8`; altura 46. Nome clipado se não couber ao lado do nível. O ponto de cor só é desenhado se houver espaço.
- Campos usados (todos confirmados em runtime): `bd.a:Lag;`, `bd.a:Image` (largura antiga), `bd.a:[I`; `ag.a:Lay;` (tipo), `ag.a:S` (HP máx), `ag.b:S` (HP atual), `ag.m:B` (nível), `ag.s:B` (estado); `ay.a:[B` (nome) e `ay.f:B` (índice de cor).
- Dev: em builds `HL_DEV_SCREENSHOTS` (somente), `HL_DEBUG_ENEMY=1` desenha uma caixa de exemplo sem combate (帝国法师兵, Lv 12, 321/456 70%) — usado para validar o layout no build_shot.

## Sessão 41 — Slots de skill/poção preenchidos e cooldown em preto sólido

- Sintomas: os ícones 12x12 ficavam com 4px de margem dentro das caixas de 20px (sobra visível embaixo) e o overlay de cooldown do original (imagem texturizada `as.z` clipada em `12*n4/s2`) parecia uma grade borrada.
- Slots maiores: caixas passaram de 20px para **26px**; o interior útil é 24x24 (moldura de 1px). `blockW = 4*26 + 3*5 + 8 + 26 = 153`, então `barW = 380-153-14 = 213` (as barras continuam largas). `labelY = slotY + slot + 2`; a contagem da poção foi para `slotY + slot - 9`.
- Ícones preenchidos: novo helper `hudDrawImageScaled` (nearest + alpha blending, respeitando clip/translação) desenha os ícones 12x12 ampliados **2x (24x24)**. Skills comuns vêm do sheet `as.u` (região `12*idx,0,12,12`); habilidades vêm de `as.i[iconId]`; a poção usa o sheet estático `as.q` (região `0,row*12,12,12`, `row = type<8 ? type : type-1`). O `bd.d:(BII)V` não é mais chamado — a tecla minúscula de 4px do original não aparece e o código de apagá-la foi removido.
- Cooldown: máscara **preta sólida** cobrindo a fração restante no topo (`oh = 24*cd/total`, 1..24). Dados: `u.j:[B` (4 slots), `u.a:[I` (cooldowns), `b.a:Lcg;` + `cg.j:[B` (ids de ícone) + `cg.a:[S` (tempo total) para habilidades, e `b.a:(I)S` por dispatch virtual para skills comuns. `cd <= 0` = pronto.
- Poção: o sprite em `as.q` tem fundo **preto opaco** e o frasco ocupa só ~2/3 da célula 12x12 — desenhado 2x direto, sobrava uma faixa escura embaixo. Correção: `hudDrawImageScaled(..., keyBlack=true)` ignora pixels pretos e o frasco é desenhado com zoom (destino 28x28, recortado por `setClip` no interior de 24px), preenchendo o slot. Slot **vazio** (pilha esgotada / sem poção atribuída): o original pinta um quadrado preto; trocamos por um **X cinza** para não confundir com cooldown. O mural de uso da poção (`b.r()` → `ci.a(by,1)`) apenas decrementa a pilha; não existe cooldown de poção — quando a pilha chega a 0 o item é removido e o slot passa a vazio.
- Dev: `HL_DEBUG_CD` forçou `cd = total/2` no slot 1 para validar a máscara (removido). `HL_DEBUG_POTION` (somente em builds `HL_DEV_SCREENSHOTS`) injeta uma poção tipo 24 na mochila para validar o ícone/contagem.

## Sessão 42 — Avisos de coleta ampliados e badges de pontos (atributo/skill)

- Avisos de item/ouro: `bd.a:([BII)V` é o método que cria a imagem de 16px do aviso (`n = duração`, imagem 12px). Um hook nativo captura os bytes do texto em `s_pickupText` e executa o original (para preservar `n`/`h`/imagem). Em `bd.d:()V` o aviso é redesenhado numa caixa preta com borda 0x4A6480 acima da faixa da HUD, com a fonte suave em **18px** (reduz para 16/14 se não couber na largura), centralizado; a imagem original continua sendo desenhada pelo bytecode e fica coberta pela faixa. A supressão de um quadro (`h`) continua respeitada.
- Badges de pontos: os dois ícones pequenos e piscantes que o original desenha em `bd.d` quando `b.a:S` (**pontos de atributo**, +3 por nível) ou `b.b:S` (**pontos de skill**, +1 em níveis ímpares) são maiores que zero agora viram badges **26x26** acima da faixa, no início do bloco da HUD: ícone original (`as.g[0]`/`as.g[1]`) ampliado para 20x20, moldura dourada (atributo, 0xFFC040) ou azul (skill, 0x60A0FF) e contagem no canto inferior direito (fonte de dígitos do jogo). Ficam visíveis enquanto houver pontos disponíveis (o original piscava).
- Dev: em builds `HL_DEV_SCREENSHOTS`, `HL_DEBUG_POINTS=1` força 3/2 pontos e `HL_DEBUG_MSG=1` injeta "获得 黑暗杀手的剑" a cada 20 quadros para validar o layout (screenshot `notify_final.png` / `notify_final_zoom.png`).

## Sessão 43 — Números de dano flutuantes: tentativa revertida

- Tentativa: os números flutuantes de ataque são efeitos `ar` ("attack result") desenhados a partir de sprites pré-renderizados (`bd.a(byte[],int,byte,byte,Object[],boolean,byte,byte,int,int)` com `as.var_java_lang_Object_arr_a`). Foi adicionado um hook nativo que redesenha esses sprites em 2x (tamanho e offsets) para ampliar os números.
- **Revertido**: o mesmo caminho desenha também os sprites dos personagens/ataques, então o resultado foi "personagens gigantes" em combate. O hook foi removido por completo; nenhum código de ampliação de dano permanece. A ampliação de fontes/números flutuantes exigiria separar apenas os sprites de número do efeito (não feito).

## Sessão 44 — Números de dano/cura/MISS movidos para as barras de HP

- Os números de combate não são o efeito `ar` (esse é a animação de ataque; o hook vazio nele foi removido e as animações voltaram). Eles são efeitos `bh` desenhados sobre o ator:
  - `bh(-4)` = dano/cura no **jogador** (criado em `b.a(ag,...)`/regeneração);
  - `bh(-5)` = dano no **monstro** (criado em `ag.a(int,byte)`);
  - `bh(-1)` = **MISS do jogador** (esquiva, criado em `b.a(ag2,...)`);
  - `bh(-2)` = **MISS do monstro** (esquiva, criado em `ag.a(b,...)`).
- Hooks: `bb.b:(Lbt;)V` captura o efeito ao ser adicionado ao ator (dono = jogador se for `u.a:Lb;`, senão monstro; tipo e valor lidos de `c:B` e `b:I`) e preenche dois popups com timer de 45 quadros. `bh.a:(II)V` suprime o desenho dos tipos -1/-2/-4/-5 (os demais continuam normais).
- Desenho em `bd.d:()V`: popup do jogador em vermelho **acima da barra de HP** (centro da barra) e popup do monstro em amarelo **abaixo da caixa de alvo** (canto superior direito, usando o retângulo atual da caixa); MISS aparece como o texto "MISS". Fonte suave 16px com sombra preta.
- Dev: `HL_DEBUG_POPUP=1` (build_shot) injeta 37 no jogador e 123 no alvo; `HL_DEBUG_ENEMY=1` desenha a caixa de alvo de exemplo (screenshots `popup_player_zoom.png` / `popup_enemy_zoom.png`).
- Ajuste visual: os números usam prefixo "-" ("-37"), fonte suave 16px desenhada em bloco 2x2 (negrito) com contorno preto nas 8 direções; cores mais fortes: jogador 0xE01818 (vermelho), monstro 0xFFB000 (âmbar) e MISS 0xD8D8D8. Validado com `HL_DEBUG_POPUP` (screenshots `popup_bold_player.png` / `popup_bold_enemy.png`).

## Sessão 45 — Diálogos com a mesma frase repetida (renderizador CJK)

- Sintoma reportado: em alguns diálogos de NPC (ex.: o aldeão deitado no quarto do East Inn 1F, mapa `06.m`, `[Villager]`/`[村民]`), a mesma frase aparecia duas vezes na caixa — a segunda linha recomeçava do início do texto após o prefixo `[村民]`.
- Causa: a caixa de diálogo é desenhada de forma **incremental** numa `Image` persistente: a cada quadro `ae` chama `bk.a(Graphics;IIII[BIII)V` com `start=var_int_e`, `prefixLen=var_int_h` (fim do quadro anterior) e `endLen=var_int_g` (fim atual), então só o trecho novo é desenhado; o que já está na imagem nunca é apagado. Nosso `CjkFont::draw` quebrava linha **recuando `p` para o último espaço** (`lastBreak`). Em chinês não há espaços dentro da frase, então o `lastBreak` ficava no espaço logo após o prefixo do falante (`$[村民]@ `); ao encher a linha, o desenho voltava para o início da fala e redesenhava a frase inteira na linha seguinte, deixando duas cópias na imagem.
- Correção: o desenho (`CjkFont::draw`, fases 1 e 2) agora **nunca recua** ao quebrar linha — apenas muda de linha e redesenha o glifo que não coube, exatamente como o bytecode original `bk.a` (que só faz lookahead de palavra via `bk.l`/`bk.k`, sem rewind). O recuo para o último espaço continua apenas em `CjkFont::pageLength`, que é quem define a fronteira de página (mesmo comportamento do `bk.a([BIII)I` original).
- Regra de ouro: qualquer alteração em `CjkFont::draw` deve manter a propriedade "cada byte é desenhado no máximo uma vez por página"; a imagem do diálogo não é limpa entre quadros. O teste rápido é abrir `06.m` pelo warp dev e falar com o aldeão no quarto superior direito (texto longo sem espaços).
- Ferramenta dev adicionada: `HL_DEV_WARP="frame:mapa:x:y:dir"` (só em builds `HL_DEV_SCREENSHOTS`) invoca `u.b:(BBBB)V` — o mesmo caminho de transição de mapa do jogo — para teleportar direto ao NPC e validar diálogos sem refazer o prólogo. Ex.: `HL_DEV_WARP="800:6:13:7:4"` cai ao lado do aldeão deitado (East Inn 1F), virado para ele.

## Sessão 46 — Terminologia zh: "野兽" (fera) → "精灵" (espírito)

- Pedido: trocar o conceito do sistema de feras (野兽/Beast) por "精灵" em todo o jogo chinês (diálogos, menus, ajuda, missões, nomes de itens).
- Substituições feitas em `assets/lang/zh` e no espelho `android/app/src/main/assets/lang/zh`, sempre com **mesmo comprimento em bytes** para não invalidar os prefixos de tamanho dos `.m` (1 byte) e `.tdf` (2 bytes):
  - `野兽` (6 B) → `精灵` (6 B) — 30 ocorrências (mapas 01/06/34/66/67/69/73/77, gm/bm/help/itmtp/q.tdf).
  - `驯兽师` (9 B) → `精灵师` (9 B) — nome do NPC/quest (Beast Keeper).
  - `兽的进化` (12 B) → `精灵进化` (12 B) — rótulo do menu de evolução (bm.tdf).
  - `养兽的许可证` (18 B) → `精灵的许可证` (18 B) — diálogo de 73.m.
- Mantidos os nomes de monstros que contêm 兽: 雪兽, 远古雪兽, 狂暴雪兽 (`enm/enm`) e 恶魔兽的爪子 (`itm/11`) — não são o sistema de feras.
- O menu in-game (ck) lê os rótulos de `/t/gm.tdf`, então `精灵` aparece automaticamente na lista 状态/物品/装备/技能/精灵/任务/系统; o menu de feras (bm.tdf) mostra 精灵师/精灵进化/装备精灵/买精灵; o painel de ajuda e a loja também foram atualizados. APKs Android e `build/assets` regenerados.
- Observação para o futuro: `tools/run_zh_full_translation.py` (NLLB) e `tools/build_zh_pack.py` regeneram os textos a partir do inglês; se forem reexecutados, reaplicar estas substituições (ou adicioná-las às overrides) para não voltar a "野兽".

## Sessão 47 — Submenus (技能/精灵/任务/系统) ampliados com fonte suave

- Objetivo: as janelas internas abertas pelo menu in-game (skills `m`, espíritos `bm`, missões `y`, sistema `ad`) continuavam com a janela padrão de 190x117 e texto pixel de 12px, enquanto o menu principal (`ck`) já era um painel de 170x202 com Noto Sans 24px.
- Solução sem reescrever cada tela: `GraphicsObj` ganhou uma transformação opcional de UI (`uiScale`, `uiOriginX/Y`, `uiOffsetX/Y`): `tela = offset + (coord - origem) * escala`. As quatro classes têm `a:(II)V` interceptado por um native que ativa a escala **somente durante o desenho** e chama o bytecode original (layout, ícones, animações e lógica intactos). `fillRect/drawLine/drawRect/drawImage/setClip/clipRect` aplicam a transformação; imagens são ampliadas por nearest (pixel-art) e clipes de "reset" do jogo (ex.: `(0,0,bw.g,bw.h)` e `(0,0,bw.g,bw.h-26)`) continuam em coordenadas de tela para não cortar o desenho.
- Escala: `s = min(2.0, (largura-24)/190, (altura-24)/117)`; em 568x320 fica **2.0** (janela 380x234) e o texto sai a 24px, igual ao menu principal; em telas estreitas reduz automaticamente.
- Texto: quando `g->uiScale != 1`, `CjkFont::draw` usa `putGlyphUi`, que mapeia a posição do layout nativo (métricas de 12px) e rasteriza cada glifo com a Noto Sans no tamanho `12*escala` (24px em 2x), anti-aliased; se a fonte suave não existir, cai no pixel font em blocos `escala x escala`. Medições (`bk.a`) continuam em unidades nativas, então centralização/quebra de linha do bytecode continuam corretas.
- Resultado: 技能 (duas colunas de skills), 精灵 (nome/nível/XP/habilidades), 任务 ("没有进行中的任务。") e 系统 (存档/帮助/选项/退出) agora aparecem em janelas grandes, centralizadas, com título em faixa preta e texto 24px suave, no mesmo esquema de cores do menu principal.
- Dev: `HL_NO_UI_SCALE=1` (build_shot) desativa a transformação para comparar com o layout original. Builds Android NÃO foram gerados nesta sessão (aguardando validação do usuário no PC).

## Sessão 48 — Diálogos aninhados do menu de sistema ampliados + fonte suave

- Pedido: as opções internas de 存档/帮助/选项 (e confirmações, ex.: "保存游戏？") também precisam do estilo do menu principal (janelas grandes, fonte suave). 退出 não precisa.
- Hooks novos, com transformação ancorada no **centro da tela** (as caixas são desenhadas em torno de `bw.i/bw.j`): `ba.a:(II)V` (caixa de mensagem/confirmação 是/否, altura lida de `a:I`), `bx.a:(II)V` (caixa de texto de save, altura `a:I`), `ai.a:(II)V` (ajuda por páginas). A escala é `min(2.0, (largura-16)/200, (altura-24)/alturaCaixa)`.
- **Atenção**: a classe `l` (opções) já tinha native próprio (`l_draw_native`, menu de configurações com 11 itens) — NÃO registrar um segundo hook em `l.a:(II)V`, senão o overlay nativo é substituído. Em vez disso, o painel in-game do `l_draw_native` foi redesenhado no mesmo estilo: 400x264 centralizado, corpo 6970180, cabeçalho/rodapé pretos, linhas pretas, rótulos e valores em Noto Sans 18px, barra de volume desenhada nativamente, valores lidos dos mesmos campos (`cj.b:B` volume, `cj.b:Z` BGM, `cj.c:Z` efeitos, `cj.a:B` velocidade, `cj.d:Z` câmera; strings `/t/com` 24=开/25=关 e 32..35=慢/普通/快/更快).
- Fonte suave: o subset da Noto não incluía caracteres usados apenas em literais C++ com UTF-8 escapado (画面/云端/作弊 apareciam como "?"). `tools/build_smooth_font.py` agora também decodifica sequências `\xNN` dos fontes e as inclui no subset (2015 → 2018 chars); a fonte foi regenerada em `assets/fonts/` e na cópia Android.
- Validado no PC: "保存游戏？" com 是/否 grandes e suaves; ajuda "基本控制" com páginas 1/2; opções 设置 com 11 linhas (声音/背景音乐/音效/游戏速度/镜头移动/语言/FPS/画面/云端/更新/作弊). APK Android não recompilado (aguardando confirmação do usuário).

## Sessão 49 — Setas ◀ ▶ apenas no volume (menu 设置)

- O cursor antigo do menu de opções (`l.b:(II)V` → `l_cursor_native`) desenhava o destaque de duas setas usando as coordenadas do layout original de 190x224 (`bw.i+25`, `startY=bw.j-88`, linhas de 18px). Com o painel novo (400x264, linhas de 20px), o destaque ficava desalinhado e aparecia sobre a linha errada.
- Correção: `l_cursor_native` agora retorna sem desenhar quando o menu é o in-game (`l.a:Z != 0`); no painel novo, as setas ◀ ▶ são desenhadas pelo próprio `l_draw_native` apenas na linha **声音** (item 0, quando selecionada), alinhadas à barra de volume (triângulos de 5px em cada lado da barra). O menu de opções da tela de título continua usando o cursor antigo.
- Validado no PC: linha 声音 mostra ◀ [barra] ▶ alinhados; demais linhas sem setas. APK Android não recompilado.

## Sessão 50 — Cursor dos submenus também escalado (技能/精灵/任务/confirmação)

- Sintoma: no menu 技能, ao entrar na seleção de linhas (segundo OK, `var_boolean_a=false`) ou no modo de distribuir pontos, o retângulo de seleção aparecia menor/deslocado em relação às células ampliadas.
- Causa: o cursor é desenhado por um método separado `b:(II)V` (`m.void_b`, `bm.void_b`, `y.void_b`, `ba.void_b`), chamado pelo `g.void_c()` **depois** do desenho principal. Os hooks de escala cobriam apenas `a:(II)V`; o cursor usava as coordenadas nativas do layout 190x117.
- Correção: `submenu_scaled_call` generalizado para invocar tanto `a:(II)V` quanto `b:(II)V` com a mesma transformação (janela 190x117 centrada, escala até 2x). Novos hooks: `m.b`, `bm.b`, `y.b` (cursor dos submenus) e `ba.b` (destaque 是/否 dos diálogos aninhados, com a transformação ancorada no centro da tela). `l.b` continua com o cursor antigo apenas no menu de título.
- Validado no PC: em 技能, após OK, a caixa de seleção envolve corretamente a célula de 普通攻击. APK Android não recompilado.

## Sessão 51 — Detalhes da skill (`av`) também ampliados

- A janela de detalhes da habilidade (`av`, aberta pelo menu 技能) desenha com o mesmo helper `g.void_a(Graphics;II)V` → janela 190x117 em `(n2-35,n3)`, ícone em `(n2-27,n3+16)` e dois blocos de texto em `(n2-7,n3+19/52)` (largura 145).
- Hook novo: `av.a:(II)V` reutiliza `submenu_scaled_draw` (mesma transformação de janela dos submenus), então a janela de detalhes abre no mesmo tamanho/estilo do menu de skills, com texto suave 24px e ícone ampliado. A classe não tem método de cursor `b:(II)V`.
- Observação: no save de teste (nível 1, sem pontos de skill) o jogo não abre `av` (retorna antes), mas a geometria do hook é idêntica à dos demais submenus já validados. APK Android não recompilado.

## Sessão 52 — Janela 装备 ampliada + painel de conjunto (套装) à direita

- A janela de equipamento (`co`, 190x117, helper `g.a`) agora usa a mesma transformação de escala dos submenus (`co.a:(II)V` e o cursor `co.b:(II)V`), com o corpus alinhado: quando há espaço (568px), a janela ampliada fica à esquerda (x=16) e um painel de 套装 ocupa a direita.
- Mecânica real do conjunto descoberta em `b.n():` o jogo compara o campo **`p.c` (byte, id do conjunto)** do capacete (slot 1), arma (slot 3) e armadura (slot 4). Se os três forem iguais e `!= 0`, soma **+2 nos cinco atributos** (`var_short_arr_b[0..4]`). Slots em `b.var_byte_arr_k = {3,4}`; equipamento no campo `b.a:[Lp;`; jogador em `u.a:Lb;`.
- Conjuntos nos dados (`assets/lang/zh/itm/00..10`, campo p.c): 1=风 (风挥剑/风之爪/风帽/风皮盔甲), 2=恐怖, 3=红狮子, 4=贝尔迪奇, 5=幻影/幽灵. O painel mostra o nome do conjunto ativo, "已集齐 3/3", "套装效果" e as cinco linhas (`力量/敏捷/体力/意志/智力 +2`); sem conjunto, mostra "未激活套装 / 需要同套装备：头盔 / 武器 / 装甲 / 集齐后全属性 +2".
- Dev: `HL_DEBUG_SET=1` força o painel ativo (风之套装) para validar o layout. Validado no PC nos dois estados; APK Android não recompilado.

## Sessão 53 — Menu de topo 套装 + guia dos 5 conjuntos

- O slot 6 do menu in-game (antigo CARD, entre 任务 e 系统) foi reaproveitado como **套装**: os rótulos `gm.tdf[11]`/`[19]` foram trocados de 卡片→套装 (zh, mesmo tamanho 6 bytes) e CARD→SETS (en, mesmo 4 bytes); a navegação deixa de pular o índice 6 e o painel do menu passa a ter 8 linhas (228px). O confirm no item 6 abre o guia (não chama o bytecode de cartas).
- Guia de conjuntos desenhado pelo próprio `ck` (estado estático `s_setGuideOpen/s_setGuideSel`, override em `ck.a:(II)Z` e `ck.a:(II)V`): janela 520x300 centralizada no estilo do menu, lista dos 5 conjuntos à esquerda e, à direita, efeito + peças + como obter. Teclas: cima/baixo alternam os conjuntos, raw 8 fecha.
- Aquisição por peça lida em runtime: drops de `/enm/enm` (localizado; até 3 nomes + "等"), loja `/itm/forshop`; casos especiais: 恐怖的头盔 = missão 「逮捕走私者路易丝」 (mapa 14, evento cmd 49/22) e também drop de 狂暴雪兽; 风挥剑/风之爪 = 制作 pelas receitas 风之挥击/风之爪 (produtos 0/17 e 3/17 de `/itm/23`). Nenhuma peça de conjunto é vendida em loja.
- Os 5 conjuntos e peças (ids p.c 1..5) estão em `kSetGuides` no natives.cpp; dados conferidos em assets/lang/zh/itm (p.c). Texto suave Noto Sans; a fonte foi regenerada incluindo os caracteres novos.
- Validado no PC: menu com 8 itens (状态…套装…系统), guia de 风/恐怖 navegando com cima/baixo. APK Android não recompilado.

## Sessão 54 — Idioma inicial padrão: chinês (zh)

- `platform_sdl.cpp`: `s_currentLanguage` agora inicia em `"zh"` (antes `"en"`), então instalações novas (PC sem `hl_settings.ini`, Android recém-instalado) abrem diretamente em chinês. Preferências já salvas em `hl_settings.ini` (`language=en` ou `zh`) continuam respeitadas; valores antigos/inválidos (ex.: pt/pt_br) mantêm o padrão zh.
- A troca continua disponível em 设置 → 语言 (English ↔ 中文). APK Android precisa ser recompilado para incluir esta mudança (não compilado ainda; aguardando o usuário pedir).

## Sessão 55 — Janelas de item (bf/aq) ampliadas e "查看详情" dispensado

- Menu 物品/材料袋 (`bf`) redesenhado nativamente como painel central de **520x250** no estilo dos demais menus: cabeçalho preto com título (`gm[14]`=物品 ou `gm[57]`=材料袋; gold `u.f` à direita no inventário), grade **9x7** (mesma ordem de `h`: linha = h/9, colunas `j=9`) com células 33x26, ícones ampliados por nearest via `bd.a` + transformação `uiScale` temporária e contagem em Noto Sans. Em telas estreitas (<430px) o painel vira grade + faixa de detalhes embaixo; em 568x320 fica grade à esquerda e coluna de detalhes (193px) à direita.
- Coluna de detalhes lê os dados reais: nome na cor da raridade (`g.c[]` = branco/amarelo/verde/magenta, campo `p.b`), tipo/raridade de `/t/itmtp` (`as.c`), nível (`p.a`), ATK (`cf.b:()S`, não `cf.a:()S` — o original usa `b()`), DEF (`am.a:()I`), classe de armadura (`am.o` → itmtp 56/57 轻甲/重甲), posto (`am.k` → `hero[4+k]`), refino (`p.d`/`am.m`), habilidade especial da arma (`cf.i` → `/t/itmatt` `as.g`), conjunto (`p.c` → itmtp 59..63), bônus aleatórios (`p.i[5]` → itmtp 45..49), data de descrição (`cp.k`). Acessórios (`q`) leem ATK/DEF/HP/SP direto da instância — a factory com `bl3=false` não carrega esses campos e chamar com `bl3=true` consumiria o RNG do jogo.
- Corrigido de passagem: o tipo 29 é a 材料袋, mas `/t/itmtp[29]` (original, nos dois idiomas) rotula "配方书" (duplicado do 23); o tipo agora é omitido para 29.
- Detalhe (`aq`) ampliado para **520x250** (mesma moldura, ícone 72x72 com borda na cor da raridade, nome/ATK/DEF/posto em Noto Sans). Para **livros de receita** (tipo 23) mostra o produto e cada material com **origem** (`掉落：<monstros>` de `/enm/enm` + `·商店` de `/itm/forshop`); é o único caso que ainda abre `aq`.
- Opção "查看详情" removida do diálogo de opções de `bf` (o painel direito já mostra tudo), exceto para livros de receita: o hook de `g.a:(BI[[B)V` remove a entrada `ck[31]` do array `{31,28}` (código 3) ou `{30,31,28}` (códigos 6/7), encolhe o array/contagem (sem opções, não abre o diálogo) e o hook `bf.a:(BB)V` remapeia o índice escolhido (3: 0→1; 6/7: 1→2) para o fluxo de 丢弃 continuar funcionando. O diálogo 丢弃？ (código 10) não é tocado.
- **Armadilha**: `g.a:(BI[[B)V` já é registrado por `LocalNet::registerNatives` (`src/midp/local_net.cpp`), que roda **depois** de `VM::registerNatives` e sobrescreve o mapa. Por isso o filtro vive em `bf_filterItemDialog` (natives.cpp) e é chamado por `G_openDialog` antes de delegar ao bytecode; registrar `g.a` em `registerNatives` sozinho não tem efeito.
- Fonte suave regenerada (`tools/build_smooth_font.py`, 2017 chars, 628.740 bytes) incluindo os literais novos (特殊/套装效果/集齐/…). Validado no PC com o warp dev: menu 物品 com info do 伐木斧, diálogo só com 丢弃, 丢弃？ com 是/否, 材料袋 com livro de receita e `aq` mostrando 掉落白熊,强盗 e `·商店`. APK Android não recompilado (regra do usuário).

## Sessão 56 — Caixa de diálogo/chat ampliada no rodapé + HUD sem moldura

- A caixa de NPC/chat/ História (`ae.a(Graphics,B)`) deixou de ser a imagem persistente de 568x37 em y=bw.h-37-(h>250?29:2) e passou a ser desenhada nativamente, **encostada no rodapé** (y = sh - altura), cobrindo as barras HP/SP/EXP e os slots 1/3/7/9/0 enquanto o diálogo está ativo. Altura = 2*linha + 18, com fonte Noto Sans suave de 21px (18px em telas de 320–479px, 15px abaixo disso); em 568x320 a caixa fica em y=252..320.
- Efeito máquina de escrever preservado: a cada quadro a caixa é limpa e o trecho `[var_int_e, var_int_e+var_int_g)` é redesenhado com `CjkFont::draw` sob `uiScale` (layout em unidades nativas de 12px, glifos em 12*escala mapeados). O retrato `/img/face` (50x60) é redesenhado no lado indicado por `by2` (>0 direita, <0 esquerda; derivado do primeiro byte `'`/`|` do texto), com o texto recuado 58px desse lado.
- Paginação: `bk.a([BIII)I` continua calculando os limites da página, mas quando a pilha de chamadas contém `ae` e maxLines=2 usa `AeDialogLayout.nativeW` (largura da área de texto já descontado o retrato) e a nova `CjkFont::pageLengthNoRewind`. Sem o recuo ao último espaço, as páginas enchem as duas linhas (o desenho já não recua desde a correção dos diálogos duplicados); antes, a única quebra no espaço após `$[falante]@ ` fazia a segunda linha terminar com 2–3 caracteres.
- Fase 3 (pergunta com 是/否, `ae.b(Graphics)`): aplicada a mesma transformação de UI ancorada no centro da tela (escala até 2x, limitada por 200x(54+6*var_int_f)), então o texto e os botões acompanham o diálogo ampliado.
- HUD: removida a moldura externa `drawRect(blockX-6, top+1, hudW+12, 44)` (0x4A6480) que envolvia barras + slots; a faixa preta, as barras e as caixas dos slots continuam. O diálogo cobre a HUD quando aberto.
- Validado no PC (warp East Inn 1F, aldeão): página 1 com duas linhas cheias (村民 + 克莱尔 na página seguinte em amarelo), caixa cobrindo as barras azuis/slots; cena de abertura (texto amarelo) no rodapé; retrato forçado (`HL_DEBUG_FACE=1`, removido depois) desenhou o rosto no canto direito com o texto recuado. APK Android não recompilado.

## Sessão 57 — Menus dos NPCs de serviço no estilo ampliado

- Objetivo: loja (你想要什么? → 购买物品/出售物品), alquimista (附魔/制作), mestre de espíritos (精灵师) e ferreiro (精炼装备), incluindo os subdiálogos, no mesmo estilo dos menus (janela grande, Noto Sans suave).
- Mapeamento das telas (decompilado/javap):
  - Comerciante: `o` (menu inicial 你想要什么?, desenhado por `ba.a(Graphics;[[B I)V` estático), `k` (lista de compra), `aw` (lista de venda), `bs` (quantidade), confirmações/mensagens em `ba`/`bx`.
  - Alquimista: `bv` (opções via `ba`, código 4), `bi` (附魔装备), `x` (制作物品), seletores `d` (lista de 6 linhas) e `h` (grade 4x7 de itens).
  - Mestre de espíritos: `cm` (lista de espíritos), `bm` (detalhe, já escalado pelos hooks do menu 精灵), `br` (comprar espírito), `z` (evolução), seletores `h`/`ba`.
  - Ferreiro: `cq` (精炼装备), seletor `d`, mensagens `bx`.
- Implementação: classes com a janela padrão 190x117 (`k`, `aw`, `bi`, `x`, `cm`, `z`, `cq`, `h`, `d`) ganharam hooks `a:(II)V`/`b:(II)V` que delegam a `submenu_scaled_draw/cursor` (mesma transformação dos submenus 技能/任务: origem `n2-35,n3`, escala até 2x, texto suave 24px, ícones ampliados). Diálogos centrados de 200px (`o`, `br`, `bs`) usam a transformação ancorada no centro de `nested_dialog_scaled_call` (como `ba`/`bx`), portanto seguem o mesmo tamanho dos menus.
- Ferramenta dev: `HL_DEV_SERVICE="frame:modo"` abre o serviço diretamente (6 ferreiro, 7 loja, 8 alquimista, 9 mestre; 17 = lista `k` sobre a loja, 18 = `bs` sobre a loja, 19 = `bi` sobre o alquimista), equivalente ao evento de mapa `u.h(modo)` + `<serviço>.void_a()`.
- **Armadilha descoberta**: `o.var_java_util_Vector_arr_a` (estoques da loja) NÃO é preenchido por `o.void_a()` — o bytecode chama `cp.a()[Ljava/util/Vector;` e faz `pop`, descartando o retorno. Quem preenche é `as.o()`, chamado ao carregar mapas de loja (`var_byte_arr_m`). Como o warp dev cai em um mapa comum, abrir a loja pelo dev causava NPE em `k.a()V`; o `debugOpenService` agora monta as listas chamando `cp.a()` e gravando em `o.a:[Ljava/util/Vector;` antes de abrir.
- Validado no PC: `o` (你想要什么), categoria (你在找什么), `k` (lista com preço/ATK/refino), `bs` (输入数量), `cm` (精灵师 com 装备/幼崽/买精灵), opções `ba` (详细信息/精灵进化), `cq` (精炼装备 + aviso de destruição), `bi` (附魔装备), `x` (制作物品 → seletor 配方书 4x7). APK Android não recompilado.

## Sessão 58 — Auditoria de fontes de equipamentos (itens sem drop)

- Pedido: descobrir se outros equipamentos, além de 眩晕锤 (4/18) e 影子杀手 (3/20), também não caem de monstros — incluindo 黑暗杀手的剑 (2/12).
- Método: para os 398 registros de equipamento (tipos 0..12 de `/itm`), cruzamos: drops de `/enm/enm` (102 monstros, todos os slots 0..4; 29→23), estoque de `/itm/forshop`, produtos das 61 receitas de `/itm/23` (bytes `[prodType][prodId]` após o desc), comandos de evento "dar item" (linha `49,t,i` seguida da linha `22,count` com count 1..127) em todos os `m/m/*.m`, e equipamento inicial por classe (`ci.d()`: tipos 1/2/3 id 0).
- Resultado: 112 equipamentos não têm drop de monstro. Destes, 9 são vendidos em loja (8 também craftáveis + 黑暗杀手的剑, 30.270 gold), 43 são produtos de receita, 2 vêm de evento/missão (风挥剑 também é receita; 黑暗胸甲) e **58 não têm nenhuma fonte no modo offline** — inclusive 眩晕锤 e 影子杀手. Lista completa em `docs/ITEM_SOURCES_AUDIT.md`.
- Validação cruzada: o comando 49/22 encontra recompensas conhecidas (ex.: 恐怖的头盔 5/18 no mapa 14), então a ausência dos itens na varredura é consistente; as tabelas en/zh de `/enm/enm` têm drops idênticos.
- Observação: a lista "sem fonte" reflete os dados estáticos offline; o serviço online original (armazém/presentes) e variantes regionais podem ter distribuído esses itens.

## Sessão 59 — Layout dos registros de equipamento e tabela VIP

- Para montar a ficha dos 58 equipamentos sem fonte, decodificamos o layout binário de `/itm/XX` (validado pelo comprimento exato de cada registro):
  - `cp`: preço int32 **little-endian** (`f.int_b`), nome (len 1B + bytes), descrição (len 1B + bytes).
  - `p`: nível exigido (`a`), raridade (`b`, 0=普通/1=稀有/2=史诗/3=英雄), conjunto (`c` 1..5); 1 byte = número máximo de atributos aleatórios (não usado em 11/12); 10 bytes = 5 pares min/max para 力量/体力/敏捷/意志/智力.
  - `am` (tipos 5,6,8,9,10; 13 bytes): `k` = posto exigido, `l` = variante de sprite, int32 = paleta (`am.a`), `m` = refino máximo, `n` = elemento, `o` = classe de armadura (0=轻甲, 1=重甲), int32 = DEF base (`am.b`).
  - `cf` (tipos 0..4): bloco `am` (13B) + int32 = ATK mínimo (`cf.c`), 1B `j`, 1B flag de habilidade (`cf.i`; na criação, flag 1 sorteia 1..6 em `/t/itmatt`). ATK exibido = `c~b`; refino soma `floor(d*3/2)` nos dois.
  - `q` (tipos 11/12): após o bloco `p`, 4 bytes (2 pares: ATK, DEF) + 4 int32 (2 pares: HP, SP); os valores são sorteados na criação dentro desses intervalos.
  - `am.a`/`am.l` são paleta/variação do sprite do herói, não atributos de combate.
- Resultado salvo em `docs/VIP_ITEMS_DATA.md` (tabela legível) e `docs/VIP_ITEMS_DATA.csv` (UTF-8 BOM, para Excel): tipo, nome, ID, nível, raridade, conjunto, ATK/DEF, elemento, habilidade, posto, armadura, refino máximo, faixas de atributos aleatórios, preço e uso em receita. São os 58 equipamentos sem drop/loja/receita/evento; a distribuição VIP (rede/gift/KEY) fica para uma etapa futura — não implementada.

## Sessão 60 — Nome do mapa maior e por 2 segundos

- A faixa do nome do mapa é desenhada por `ah.e:()V`: a imagem do nome é criada em `ah.a(byte[])` com fonte bitmap de 12px (16px de altura) e o timer `ah.g` começa em 10, decrementando um por quadro (≈0,66 s a 15 FPS). A animação usa clipes de 8px (entrada/saída) e a faixa tem 24px.
- Novo hook `ah.e:()V` (nativo): antes de executar o bytecode, lê `ah.g`; quando `g == 10` (ou o array do nome muda com `g > 0`), copia `ah.i:[B` e reinicia um prazo real de **2 segundos** com `std::chrono::steady_clock`. Enquanto ativo, zera `ah.g` para suprimir a faixa original. Depois do bytecode, desenha a faixa nova: largura total, altura `fonte+16`, preto com linhas 14663551/0x2A3A4A, texto Noto Sans (26px em 568x320; reduz até caber em `largura-40`) com sombra de 2px. Em telas estreitas a fonte cai para 22/18px; sem a fonte suave, usa o pixel font 2x.
- Posição mantida no mesmo ponto do original (`y = sh/4` quando `sh > 150`, senão 17). Independe do FPS (tempo real) e reinicia a cada troca de mapa, inclusive no warp dev.
- Validado no PC: 东方酒店1F e 凛冬之心-东部市中心 aparecem grandes, permanecem ~2 s e somem; mapa normal após o warp. APK Android não recompilado (regra: só quando o usuário pedir).

## Sessão 61 — Menu 装备 sem "ATK/DEF/HP"

- O menu de equipamento (`co`) tinha dois lugares com rótulos em inglês:
  1. Linha de atributos do personagem: imagens `as.h/i/f` com "ATK/DEF/HP" + números, em coordenadas nativas (n2+5/44/82, n3+83), valores `b.g:I` (ATK), `b.i:I` (DEF), `b.a:I` (HP).
  2. Rodapé do item selecionado: `g.a(...,bl2=false)` desenha `"ATK"/"DEF"+valor` alinhado à direita em (co.n2+128, co.n3+106), com valor `cf.b:()S` (arma) ou `am.a:()I` (armadura).
- Correção no `co_draw_native` (após o desenho original, com a transformação de escala já limpa):
  - Cobre a linha antiga com a cor do corpo (6970180) e desenha `攻击/防御/生命` + valores com Noto Sans (rótulos dourados 0xFFD76A, valores brancos), reduzindo a fonte se não couber; lê `co.a:Lb;` e os campos `b.g:I/b.i:I/b.a:I`.
  - No rodapé, obtém o item com `co.a:(B)Lcp;` (cp_a), cobre apenas a largura nativa do texto original ("ATK"/"DEF"+valor, medida com `CjkFont::measureWidth`) e redesenha `攻击 N`/`防御 N` alinhado à direita, na mesma posição, dentro do clip da janela.
- Validado no PC: linha vira `攻击 17 防御 3 生命 156`; com o machado equipado o rodapé mostra `伐木斧 / 精炼等级 0/5 / 攻击 6` (sem ATK). APK Android não recompilado (regra do usuário).

## Sessão 62 — Ajustes para Android em retrato (guia de conjuntos, HUD e caixa do alvo)

- **Guia 套装 fechava mas não sumia da tela**: `bd.keyPressed` converte -7 em 8 e o `ck.a:(II)Z` original fecha o menu nesse código; o estado fechava, porém `g.void_c` só redesenha o painel do menu (flag `e`), não o mapa atrás — como o guia cobre uma área maior que o painel, o framebuffer mantinha o guia. Novo `ck_forceMapRedraw` grava `bd.g:Z = 1` (campo privado `g`) e `bd.a:Z = 1` (static `var_boolean_a`) ao fechar; o `bd.paint` então chama `u.var_ah_a.e()` + `this.d()` e repinta o mapa/HUD antes do painel. `ck_input_native` aceita `k2 == 8 || k2 == -7 || k1 == -7` para voltar.
- **Guia em retrato**: para `sw < 420` o guia deixou o layout de duas colunas (lista de 140px + detalhes, que sobrava ~42px para o texto) e virou uma coluna: painel `sw-8` × `sh-8`, título 15px, cinco abas com nomes curtos (风/恐怖/红狮/伯迪奇/幻影), nome do conjunto 13px, efeito 10px e peças 12px com origem em 10px quebrada em até 2 linhas (`guideWrap`). O layout largo (520x300) continua igual em 568x320.
- **HUD em retrato**: `bd.d:()V` agora usa `narrowHud = sw < 420`. Em retrato a faixa tem 66px: HP/SP/EXP ocupam a largura toda (228x11, em `top+2/14/26`, passo 12, valor dentro da barra) e os cinco slots (17px, ícones 15px) ficam centralizados embaixo (`top+39`), com as teclas 1/3/7/9/0 em `top+57`. No layout largo nada mudou (faixa 46px, barras 12px, slots 26px à direita).
- **Caixa do alvo em retrato**: `hudDrawEnemyBox` usa `compact = sw < 420`: nome 12px, `Lv` 9px, largura mínima 136px (máx. 190), altura 34px e barra de HP de 10px com valor 9px. Antes o mínimo de 200px ocupava 83% da tela de 240px. Em 568x320 permanece 200px+/46px/16px.
- Validado no PC com render 240x320 (`aspect_mode=1`) e 568x320 (`aspect_mode=2`): guia abre/fecha sem restos (mapa repintado), abas trocam com cima/baixo, HUD com barras de largura total e slots pequenos, caixa do alvo compacta (`HL_DEBUG_ENEMY`). APK Android não recompilado (regra do usuário).

## Sessão 63 — Minimapa ampliado

- O minimapa é a tela `u.var_int_a == 11` (segurar `*`, raw 42); `bd.paint` chama `u.var_ah_a.h()` (`ah.h:()V`), que desenhava cada tile como um quadrado de `f = 2px` — num mapa 32x32 o minimapa ficava 64x64. O desenho é um **overlay**: o mapa principal continua visível em volta (o `bd.paint` já desenhou `u.var_ah_a.e()` antes), então o hook não pode pintar a tela toda de preto.
- Novo hook nativo `ah.h:()V` (`ah_minimap_native`) substitui o bytecode: lê `ah.d:B`/`ah.e:B` (dimensões), a grade `ah.c:[[B`, o tipo `ah.c:B`, a paleta `ah.a:[I` e o nome `ah.i:[B`. O tile é dimensionado para o maior lado do minimapa ficar em `min(sw-64, sh-titleH-96)` no retrato e `min(sw-96, sh-titleH-96)` no widescreen (3..16px/tile); num mapa 32x32 isso dá 160x160 em 240x320 e 192x192 em 568x320, deixando ~48–69px de mapa principal visível em cima/embaixo. Só a faixa do título (22/24px, Noto Sans 15/18px) e o retângulo do minimapa são pintados; o resto do framebuffer é preservado.
- Cores do terreno seguem o original (variante 0/2 → cores 0/1, 1/6 → 2/3, demais → 4/5). **Armadilha**: a checagem de tiles azuis (NPCs, portas, escadas/“caminhos”) é o método estático `ae.a:(B)Z` (nome canônico do javap); o CFR o renomeia para `boolean_a` e registrar/buscar esse nome faz o hook não achar o método e nenhum tile ficar azul. O resultado é cacheado por valor absoluto do tile (1..127) durante o quadro, e o total de grupos vem de `ah.a:[Ljava/lang/Object;`.
- O jogador continua piscando com `bw.l` (int, incrementado e reiniciado em 99 como no original), agora como um quadrado vermelho de até 6px com borda preta; a posição vem de `u.a:Lb;` e dos campos `bl.h:B`/`bl.i:B` (coordenadas em tiles).
- Validado no PC: 东方酒店2F em 240x320 (160x160) e 568x320 (192x192), com o mapa principal visível em volta; warp para 东方酒店1F (mapa 6, 13,7) mostrou o NPC ao lado do jogador e as portas/escadas em azul 0x397DFF, mais o jogador em vermelho. APK Android não recompilado.

## Sessão 64 — Travamento da tela de itens após guardar/retirar no 本地仓库

- **Sintoma (Android e PC):** depois de guardar ou retirar um item no armazém local, a tela de itens (`a`) para de responder a todas as teclas — não troca de aba, não move o cursor e nem o ESC funciona; na tela de ouro o estado também ficava inconsistente. O usuário relatou como "卡死、动不了".
- **Causa:** as respostas de sucesso de op 19/11/20 chamam `r.void_a(9)` (`r.a:(I)V`). O bytecode original cria o bx "Server processing complete!" e em seguida chama `this.b((byte)3)`, que grava `r.var_byte_c = 3` e `r.var_byte_d = -1`. O hook nativo `R_netStatus` (local_net.cpp) dispensava o bx e só gravava `var_byte_d = -1`; `var_byte_c` permanecia em 0 (valor gravado por `R_netDialog` ao simular o "Processing..." já confirmado). Tanto `a.boolean_a` quanto `aa.boolean_a` começam com `if (r.var_byte_c != 3 ...) return true`, então com c=0 toda entrada era engolida — inclusive a troca de aba (LEFT/RIGHT) e o ESC.
- **Correção:** `R_netStatus` agora grava também `r.c:B = 3` (equivalente ao `b((byte)3)` do original) antes de zerar `var_byte_d`. Log: `[LocalNet] aviso 'processamento concluido' dispensado (estado 3)`.
- **Validação A/B no PC (build_shot + HL_KEYSCRIPT):** mesmo roteiro (título → 本地仓库 → personagem → 物品 → 网络 → 下移, que envia op 11). Sem a linha `c=3`, após a retirada os RIGHT/DOWN eram ignorados: as capturas 1120/1220 permaneciam idênticas e a aba continuava em 网络; com a linha, o RIGHT seguinte trocou para 单人 e a lista atualizada apareceu. O log confirmou `c antes=0 depois=0` no controle e `estado 3` na versão corrigida.
- **Observação:** o mesmo `void_a(9)` cobre o ouro (op 20), então a correção restaura o estado também após transferências de ouro bem-sucedidas. Falhas (msgs 17/20) continuam executando o bytecode original, que já grava c=3. APK Android não recompilado (regra do usuário).

## Sessão 65 — Ícones dos slots de skill 3/7/9 cortados pelo clip dos rótulos

- **Sintoma (Android):** em paisagem, os slots 3/7/9 continuavam com uma faixa preta na base mesmo depois de o cooldown terminar ("meio preto"); em retrato, os ícones 3/7/9 não apareciam — só o ícone do slot 1.
- **Causa:** o rótulo de cada slot é desenhado por `f.a:(Ljavax/microedition/lcdui/Graphics;IIIII)V`, que ao terminar restaura o clip da HUD original via `bd.c()`: `(0, 0, bw.g, bd.b)` com `bd.b = bw.h - 26` (294 em 320). Como o rótulo do slot `i` é desenhado logo depois do ícone do slot `i`, o ícone do slot seguinte já é desenhado com esse clip de 294px. Em retrato os slots ficam em `slotY = 293` e o interior do ícone em `294..308` — fora do clip, invisível; em paisagem o interior fica em `278..301`, então as 7 linhas inferiores (de 24) eram cortadas, o que parecia uma faixa "meio preta" após o cooldown. O slot 1 escapava porque entra no laço com o clip cheio.
- **Correção:** em `bd_hud_native`, repor `g->setClip(0, 0, sw, sh)` após cada chamada de `f.a` no laço dos slots. Isso também devolve o X cinza do slot de poção vazio, que era cortado em retrato.
- **Correção extra:** o ícone de habilidade agora é escolhido por `cg.j[idx]` (id dentro de `as.i`), fiel ao bytecode `bd.c:(BII)V`; antes usávamos `as.i[idx]` (índice da definição), o que mostraria o ícone errado para habilidades aprendidas.
- **Validação (build_shot, PC):** injeção temporária de skills comuns `{1,2,3,4}` nos quatro slots, com `aspect_mode=1` (240x320) e `aspect_mode=2` (568x320). Antes: retrato sem ícones nos slots 3/7/9; paisagem com a base dos ícones cortada. Depois: os quatro ícones completos e o X da poção visíveis nas duas resoluções. Injeção removida; `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 66 — Menu de cheats localizado (zh/en) e texto CJK na UI SDL

- **Pedido:** em 系统 → 选项 → 作弊, o diálogo de cheats deve aparecer em chinês quando o idioma é `zh` e em inglês quando é `en`.
- **Textos:** `cheats.cpp` ganhou um helper `trText(en, zh)` que consulta `Platform::getCurrentLanguage()`; título, subtítulo, seis itens, tags (`[ 已开启 ]`/`[ 已关闭 ]`, `[ 执行 ]`, `[ 退出 ]`), rodapé e mensagens de feedback passaram a ter as duas versões. Os nomes das patentes vêm de `/t/hero.tdf` (índices 4..17 e 28) — 新兵/佣兵/轻步兵/轻骑兵/下士/百夫长/侍从/初级骑士/正式骑士/骑士团成员/骑士队长/皇家卫兵/皇家卫队长/指挥官/最高指挥官 — em vez de tradução inventada.
- **Problema de fonte:** a UI SDL usava o atlas Inter baked apenas em U+0020..U+00FF; `drawTextColored`/`getTextWidth` simplesmente ignoravam codepoints > 255, então os textos chineses ficariam invisíveis ou com largura errada. Foi adicionado em `platform_sdl.cpp` um renderizador CJK sob demanda: lê `fonts/NotoSansSC-Regular-subset.ttf` (o mesmo do CjkFont), rasteriza cada glifo com stb_truetype em uma textura cacheada por `(codepoint, tamanho)`, mede avanços com `stbtt_GetGlyphHMetrics` e usa `ScaleForPixelHeight` + ascent da fonte para a linha de base. `drawTextColored` e `getTextWidth` detectam caracteres > U+00FF e desviam para esse caminho; strings ASCII continuam usando o Inter.
- **Subset da Noto:** `tools/build_smooth_font.py` recolhe caracteres UTF-8 de `src/` e `assets/lang/zh`; os literais chineses novos entraram automaticamente. O subset passou de 2012 para 2019 caracteres (inclui 执/衔), 629.372 bytes, gravado em `assets/fonts/` e no espelho Android. Sem isso, `[ 执行 ]` e `军衔` sairiam como glifos ausentes.
- **Dev:** novo hook `HL_DEBUG_CHEATS=<frame>` (somente `HL_DEV_SCREENSHOTS`) chama `Platform::openCheats(&vm)` no quadro indicado, permitindo abrir o modal sem navegar pelo menu de opções. Como o modal é desenhado no `SDL_Renderer` (fora do framebuffer), a validação usou captura de tela do desktop.
- **Validação no PC:** com `language=zh` o modal mostrou 作弊菜单/开发者 / 作弊模式/无敌模式（生命无限）/无限SP（魔力无限）/零冷却（技能瞬发）/增加金币（+100,000 G）/荣誉军衔 / 称号/最高指挥官/关闭 / 返回游戏 e rodapé em chinês, com glifos nítidos; com `language=en` continuou idêntico ao original (CHEAT MENU, God Mode…, Supreme Commander…). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário); o novo subset da fonte já está em `android/app/src/main/assets/fonts/`.

## Sessão 67 — Menu in-game compacto no retrato, alinhado aos submenus

- **Sintoma (Android, retrato):** o menu in-game (状态/物品/装备/技能/精灵/任务/套装/系统) ficava grande demais — painel fixo de 170x228 com texto de 24px — e, ao abrir 系统 (ou outro submenu), a janela pequena do submenu (216x133, texto ~14px) aparecia sobre o menu grande, que continuava visível em cima e embaixo: "一大一小".
- **Causa:** `ck_draw_native` desenhava o menu com layout fixo de 24px/26px por linha, independente da tela. Os submenus usam `computeSubmenuUi`, cuja escala em 240x320 é limitada pela largura da janela original de 190px: `s = (sw-24)/190 = 1.136` → janela 216x133 e texto ~14px. Como o menu tinha 228px de altura, o submenu de 133px não o cobria.
- **Correção:** a escala foi extraída para `computeUiScale(sw, sh)` (usada pelos submenus). Em retrato (`sw < 420`), `ck_draw_native` passa a usar a mesma escala: fonte `max(12, round(12*s))` = 14px, altura `round(117*s)` = 133px (igual à dos submenus), largura `max(round(120*s), conteúdo)` = 136px, 8 linhas de 16px com texto centralizado verticalmente. O submenu (190*s de largura) agora cobre o menu por completo no mesmo y, sem sobras. Em paisagem (568x320) o layout grande de 170x228/24px continua igual.
- **Validação no PC (240x320):** menu com 136x133/14px, legível e proporcional; ao abrir 系统, a janela de 216x133 cobre 100% do menu e o texto dos dois fica no mesmo tamanho. Em 568x320 o menu permaneceu idêntico ao anterior. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 68 — Texto nítido no retrato: pixel font em vez de Noto pequeno

- **Sintoma (Android, retrato):** depois de compactar o menu in-game para 136x133, os textos ficaram borrados. O mesmo já acontecia, em menor grau, com os submenus ampliados no retrato.
- **Causa:** o framebuffer do jogo é 240x320 e o Android o amplia (~4,5x) com nearest. Em retrato o menu/submenus usavam Noto Sans anti-aliased em ~14px (12*1.136); ao ampliar, as bordas de antialiasing viram blocos grandes e o texto parece embaçado. Em 24px (paisagem, escala 2x) o detalhe é suficiente e o problema não aparece.
- **Correção:** abaixo de 18px efetivos, usar o pixel font Fusion 12px (o mesmo dos diálogos), que permanece nítido após o upscale:
  - `CjkFont::putGlyphUi` só usa Noto suave quando `pixelSize >= 18`; caso contrário cai no glifo pixel de 12px (escala inteira `round(uiScale)`, 1x em retrato).
  - `ck_draw_native`, no retrato, desenha os rótulos com `drawScaled(..., 1)` em 12px; a altura das linhas (16px) e o painel de 133px continuam iguais. Em paisagem permanece Noto 24px.
  - Assim menu principal e submenus (系统/技能/精灵/任务) usam o mesmo pixel font no retrato, mantendo tamanho e nitidez coerentes.
- **Validação no PC (240x320):** menu 136x133 e janela 系统 216x133 com texto pixel de 12px, bordas limpas e mesma altura; em 568x320 o caminho `s=2` continua usando Noto 24px sem mudanças. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 69 — Rótulos ATK/DEF da lista de equipamentos em chinês

- **Sintoma (zh):** no menu 装备, ao escolher um item e tocar em 装备, a janela 选择装备 mostrava "ATK6"/"DEF8" (e "Attack"/"Defense"/"HP"/"SP" em consumíveis) em inglês.
- **Causa:** esses textos são literais fixos do bytecode em `g.java` (`(bl7 ? "ATK" : "DEF") + n4`, `"Attack"`, `"Defense"`, `"HP"`, `"SP"`), desenhados por `bk.a(Graphics;II[BII)V` — o overload de 6 args que calcula alinhamento e chama o desenho de 9 args. Só o overload de 9 args estava hookado para zh, então o conteúdo continuava em inglês.
- **Correção:** novo hook `bk.a:(Ljavax/microedition/lcdui/Graphics;II[BII)V` (`bk_draw6_native`). Em zh, se o texto começa com `ATK`/`DEF` troca por `攻击`/`防御` + resto (ex.: `ATK6` → `攻击6`), e traduz os literais exatos `Attack`/`Defense`/`HP`/`SP` para `攻击`/`防御`/`生命`/`技能`. Depois executa o bytecode original do 6-arg (`invokeRaw`), que mede a largura com `bk.a([B)I` e desenha pelo 9-arg — ambos já roteados para o CjkFont — mantendo alinhamento e quebra corretos. Em `en`, o hook chama o original sem alterações.
- **Dev:** `HL_DEBUG_EQUIP=1` (somente `HL_DEV_SCREENSHOTS`) injeta uma arma (tipo 0, id 0) na mochila para validar a lista de equipamentos sem um save avançado.
- **Validação no PC (240x320):** a janela 选择装备 lista a arma injetada e o rodapé mostra `双手剑 / 精炼等级 0/5 / 攻击6` (antes seria `ATK6`); DEF/Attack/Defense/HP/SP usam a mesma chamada. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 70 — Painel 状态: colunas à esquerda, cores e experiência adaptativa

- **Sintomas (zh, retrato):** a coluna esquerda (等级/生命/技能/攻击/暴击) começava em `x0+92`, embora o sprite do retrato ocupe só ~`x0+5..x0+45`; com nível/experiência altos, `等级 NN` era coberto por `经验 ...`. Todos os textos eram brancos, sem hierarquia visual.
- **Layout:** em retrato a janela passou de 220 para 232px de largura (`x0 = n2 - (W-120)/2`), e a coluna esquerda foi para `x0+62`, logo após o retrato; a direita continua alinhada a `x0+W-8`. 生命 e 技能 ficam em linhas próprias com o valor à direita; 攻击/防御 e 暴击/闪避 dividem a linha em dois pares.
- **Experiência adaptativa:** a linha 等级/经验 calcula a largura dos dois lados; se `cur/max` não couber, mostra a porcentagem (ex.: `经验 52%`), eliminando a sobreposição mesmo em nível alto. Se couber, mantém `cur/max` exato.
- **Cores:** rótulos em dourado `0xFFD76A` (título 状态 também); valores por tipo — 经验 verde `0x9FE0A0`, 生命 rosa `0xFF9C9C`, 技能 azul `0xC0D8FF`, 攻击 laranja `0xFFC080`, 防御 menta `0x9FE0C0`, 暴击 dourado, 闪避 lilás `0xC8A0FF`; atributos com valor branco; pontos livres em amarelo.
- **Dev:** `HL_DEBUG_STATUS=1` (somente `HL_DEV_SCREENSHOTS`) força nível 99, 4567/4567 HP, 1234/1234 SP, exp 1234567/2345678 etc., para validar que nada sobrepõe.
- **Validação no PC (240x320):** com valores normais e com os valores altos do dev hook, `等级 99 / 经验 52%` e os demais pares ficam alinhados sem sobreposição. `build` e `build_shot` recompilados.
- **Sobre o texto borrado nos submenus:** o código já usa o pixel font de 12px para escalas <18px desde a Sessão 68 (`putGlyphUi` e `ck_draw_native`); o APK instalado pelo usuário é anterior a essa correção, por isso ainda mostra o Noto de ~14px borrado. É preciso recompilar o APK para incluir a correção. APK Android não recompilado nesta sessão (regra do usuário).

## Sessão 71 — Texto dos menus do retrato em resolução nativa (overlay SDL)

- **Problema de fundo:** no retrato o jogo renderiza em 240x320 e o Android amplia ~4,5x. Qualquer texto de 12~14px (Noto ou pixel font) nasce com pouca resolução; o Noto anti-aliased fica borrado e o pixel font pequeno parece "cortado"/serrilhado. Aumentar a fonte não cabe nos layouts de 190x117.
- **Solução:** o texto dos menus deixou de ser rasterizado no framebuffer no retrato. `CjkFont` ganhou um registro de glifos (`ScreenGlyph`: codepoint, posição do cursor, linha de base, tamanho, cor e clip). Durante o desenho de um menu:
  - `drawSmooth` e `putGlyphUi` registram cada glifo e **não** o desenham no framebuffer;
  - `bpText` (painel 状态) usa `recordPixelGlyphs`, preservando os avanços do pixel font usados no layout;
  - `ck` usa Noto no tamanho do layout quando a gravação está ativa.
- **Quem inicia um grupo:** `CjkFont::beginMenuOverlay()` no início de `ck`, `submenu_scaled_call` (só no desenho, não no cursor), `nested_dialog_scaled_call`, `bp`, `co`, `bf` e `l` (opções). Um menu filho limpa os glifos do pai (o filho cobre o pai), evitando texto "fantasma" do menu anterior.
- **Persistência:** os menus só são redesenhados quando algo muda; por isso os glifos ficam válidos entre quadros. `finalizeScreenGlyphs()` (após o paint) tira uma assinatura de cor em 3x2 pontos nas bordas da área de texto; `overlayGlyphsValid()` (no `present`) compara com o framebuffer atual. Se o mapa foi repintado por cima (menu fechou), a assinatura falha e o overlay é descartado. Foi validado abrir 任务 e voltar: o texto do menu pai reaparece corretamente e não sobra texto da subjanela.
- **Desenho:** em `Platform::present`, depois de `SDL_RenderCopy` do frame 240x320, `drawMenuTextOverlay()` redesenha cada glifo com o Noto Sans SC no tamanho `tamanho_fb * (gameRect.w / 240)` (ex.: 14px → ~63px num celular 1080), com clip mapeado. Como o glifo é vetorial, o resultado é suave de verdade, não um upscale.
- **Escopo:** ativo apenas no viewport 3:4 (`g_screenWidth < 420`) e fora do Switch TATE (o caminho de rotação não desenha o overlay). Em 568x320 nada muda (Noto 24px já é nítido); no Switch TATE o framebuffer continua como antes.
- **Dev:** `HL_DEBUG_OVERLAY=1` loga gravação/assinatura; `HL_NO_FRAME_PACER=1` roda a ~1ms por quadro (mantendo tempo real para o load do save) para testar fluxos longos rapidamente.
- **Validação no PC (240x320, janela 960x720):** menu principal, 状态 (nova paleta), 物品, 装备, 技能 e 任务 (incluindo abrir/voltar) verificados por captura de tela: texto Noto suave em resolução nativa, sem resíduos ao fechar submenus. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 72 — Overlay: resíduo ao fechar, dígitos sobrepostos e paisagem

- **Resíduo branco ao sair do menu:** `finalizeScreenGlyphs()` limpava a assinatura do framebuffer **antes** do early-return (`if (!s_menuOverlay ...) return`). Como os menus só são redesenhados quando algo muda, nos quadros seguintes a assinatura ficava vazia; `overlayGlyphsValid()` então retornava `true` cedo e o texto nunca era descartado — o painel era repintado pelo mapa, mas as letras continuavam na tela. Correção: a assinatura só é limpa/recalculada quando um menu foi realmente desenhado naquele quadro; caso contrário mantém a anterior.
- **Assinatura mais robusta:** a comparação de 6 pontos podia coincidir com as cores do mapa (o corpo do painel é marrom, parecido com os tijolos). Agora `finalizeScreenGlyphs()` guarda uma amostra em grade (~6000 pixels) do retângulo do texto; `overlayGlyphsValid()` conta quantos pixels mudaram e descarta o overlay quando >25% mudou. Pequenas animações (cursor piscando) ficam abaixo do limite; o mapa repintando o menu muda a maioria.
- **Dígitos encostando no ideograma ("攻击6"):** o layout do bytecode usa os avanços do pixel font (12px por CJK, 6px por dígito), enquanto o overlay rasteriza Noto no `pixelSize` arredondado (ex.: 14px). O dígito do Noto é mais largo que o slot reservado e invadia o caractere anterior. `ScreenGlyph` agora guarda `advanceFb` (o avanço do layout); no present cada glifo é comprimido horizontalmente para caber exatamente no seu slot (`fit = avanço_layout / avanço_Noto`). Aplicado em `putGlyphUi`, `drawSmooth` e `recordPixelGlyphs`.
- **Paisagem também suave:** o overlay deixou de ser exclusivo do viewport 3:4 (`g_screenWidth < 420`). Agora é usado em retrato e paisagem (exceto Switch TATE), então 状态, 物品 (inclusive a descrição à direita), 装备, 技能, 任务, 系统 e lojas também ficam em resolução nativa no 568x320; o Noto de 24px do framebuffer deixa de ser ampliado.
- **Validação no PC:** sair do menu principal deixa o mapa limpo (`res5_after.png`); a janela 选择装备 mostra `攻击6` sem sobreposição (`ov_eqlabel2.png`); em 568x320, menu principal, 状态 e 物品 com texto suave (`land_menu.png`, `land_status.png`, `land_items.png`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 73 — Menu inicial (新游戏/继续游戏) com fonte suave

- **Telas:** o menu inicial é desenhado por `bg.a:(II)V` (itens de `as.var_e_a`/`/t/com.tdf`, ex.: 新游戏/继续游戏/设置/帮助) e a tela de abertura por `cd.paint(Graphics)` (PRESS ANY KEY, versão). Nenhuma das duas passava pelo overlay.
- **Hooks:** `bg.a:(II)V` e `cd.paint:(Ljavax/microedition/lcdui/Graphics;)V` agora chamam `CjkFont::beginMenuOverlay()` e executam o original. Assim o texto dessas telas entra no mesmo overlay SDL em resolução nativa.
- **Texto de 6 args sem uiScale:** os rótulos dessa tela usam `bk.a(Graphics;II[BII)V` com alinhamento (1 = centro, 4 = esquerda, outro = direita). Em zh, quando a gravação está ativa, `uiScale == 1` e o alvo é a tela, o hook agora calcula a largura pelo pixel font (mesma regra do método original), aplica o offset de alinhamento e registra os glifos via `recordPixelGlyphs` — sem desenhar no framebuffer. Em janelas escaladas (`uiScale != 1`), continua o caminho original que passa pelo `putGlyphUi` (também gravado). `recordPixelGlyphs` passou a somar `transX/transY` para casar com o desenho normal.
- **Validação no PC:** título em retrato (`title_portrait.png`) e em 568x320 (`title_land.png`) com 继续游戏 e V.1.0.2/versão nativa suaves; o resto do logo continua pixel-art. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 74 — Resíduo do título (V.1.0.2/v0.2.18): limpeza determinística

- **Sintoma:** depois de sair da tela de título/menu inicial, os textos `V.1.0.2` e `v0.2.18` (e às vezes o logo textual) continuavam como fantasmas brancos sobre o mapa/tela de save.
- **Causa:** fundo preto nos dois lados da transição. A assinatura de pixels (~6000 amostras, limite de 25%) comparava preto com preto e considerava o overlay válido, mesmo a tela tendo mudado.
- **Regra nova (determinística, não heurística):** sempre que a tela/menu muda, o overlay é limpo explicitamente:
  - `main.cpp`: se o Canvas ativo (`g_display->current`) ou as dimensões do viewport mudarem (título→save/jogo, troca de proporção/rotação), `CjkFont::clearScreenGlyphs()`.
  - Teclas de voltar/cancelar (8, -7, 55, 27) em `sendKeyPressed`: limpa o overlay depois de entregar a tecla.
  - `bg` (menu inicial): confirmar (FIRE) limpa — pode abrir subjanela ou iniciar o jogo.
  - `ca` (diálogo de save/存档位): o desenho chama `beginMenuOverlay()` (novo grupo, descarta o logo/versão do bg) e qualquer entrada limpa o overlay.
  - A assinatura de framebuffer permanece apenas como última rede de segurança; telas com fundo igual não dependem mais dela.
- **Validação no PC:** título → 继续游戏 → seleção de save: sem V.1.0.2/v0.2.18 sobre a lista (`title_slot.png`); título → carregar save → mapa: tela limpa (`title_to_game2.png`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 75 — HUD suave, camadas de texto e menu sem duplicação

- **HUD (HP/SP/EXP, caixa do alvo, avisos, diálogos):** o texto do jogo fora dos menus também passou para o overlay em resolução nativa. Foram criados três grupos de glifos:
  - `World` — mapa/nome do mapa/diálogos: regravado a cada quadro (o jogo redesenha essas telas continuamente);
  - `Hud` — barras e caixa do alvo: **persistente até `bd.d:()V` rodar de novo**, porque o jogo **não redesenha o rodapé enquanto um menu está aberto** (o framebuffer antigo permanece);
  - `Menu` — persistente como antes, com assinatura de framebuffer.
  O `bd_hud_native` chama `CjkFont::beginHudOverlay()` no início para substituir o HUD gravado.
- **Sem HUD sobre painéis:** cada glifo de HUD/World guarda a cor do framebuffer no fundo do seu slot. No present, se esse pixel mudou (um painel de menu cobriu o local), o glifo é omitido. Assim os números de HP/SP/EXP não aparecem mais por cima do painel de 物品/材料袋.
- **Menu sem texto duplicado:** o `ck` chama `suspendGlyphRecording()` antes de executar a janela original (120x117), que é totalmente coberta pelo painel novo; em seguida `beginMenuOverlay()` e desenha os rótulos ampliados. Antes a janela antiga também era gravada e aparecia como fantasma atrás/sobre a nova — era o "menu de retrato fantasma" no paisagem.
- **Troca de orientação:** a limpeza determinística por mudança de Canvas/viewport (Sessão 74) descarta os glifos do layout anterior; a assinatura de framebuffer cobre o restante. O teste de alternância 3:4↔16:9 não mostrou texto do menu anterior sobre o novo.
- **Validação no PC:** HUD e caixa do alvo suaves em retrato (`hud_smooth.png`) e 568x320 (`land_hud_smooth.png`); menu aberto mantém HUD visível e sem duplicação (`hud_menu2.png`, `land_menu2.png`); itens não deixam números de HUD sobre o painel (`items_hud2.png`); diálogo do NPC permanece suave (`dialog_smooth.png`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 76 — Voltar em menus sem apagar o HUD

- As teclas de voltar/cancelar (8, -7, 55, 27) agora chamam `CjkFont::clearMenuGlyphs()` em vez de `clearScreenGlyphs()`. O texto do menu é descartado (evita resíduo), mas o HUD persistente (HP/SP/EXP e caixa do alvo) continua visível ao voltar de um submenu para o menu pai — o jogo não redesenha o rodapé nesse estado.
- Canvas/viewport mudam continuam limpando **tudo** (HUD pertence à tela anterior); o `ca`/`bg` do menu inicial também limpam tudo (não há HUD).
- Validação: abrir 状态 e voltar para o menu principal mantém `156/156 100%`, `72/72 100%`, `0/80 0%` visíveis (`menu_back_hud2.png`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 77 — Folga horizontal no slot dos glifos do overlay ("攻击6" no paisagem)

- **Sintoma:** no diálogo 选择装备 em 568x320, o rodapé do item mostrava `攻击6`/`防御8` com o número praticamente encostado no ideograma (o usuário relatou sobreposição no APK Android).
- **Causa:** o `fit` da Sessão 72 comprime o dígito para o slot do pixel font (6px nativos = 12px no framebuffer com uiScale 2), mas o ideograma anterior ocupa o slot inteiro: no Noto, a tinta de 攻击/击 vai de ~3px até ~51px de um avanço de 54px, então o glifo termina praticamente na borda do slot. Medição no PC (janela 960, `sx=1.690`, glifos 24px): `advFb=24` e `natural=34.2` → `fit=1.186` para CJK (tinta preenche 100% do slot) e `advFb=12`/`natural=19.0` → `fit=1.068` para o dígito. O vão visível vinha só do bearing esquerdo do dígito (~4px físicos).
- **Correção:** em `drawOverlayGlyphList`, quando há avanço de layout (`advWin > 0`), o `fit` recebe uma folga de 6% (`fit *= 0.94`). Os glifos ficam ancorados no início do slot e terminam 6% antes da borda, garantindo separação constante em qualquer resolução/escala de janela, sem mexer na posição do layout (o texto continua centralizado pelo `measureWidth` do bytecode).
- **Validação:** perfil de tinta na mesma janela: antes `攻→击` = 5px e `击→6` = 8px; depois `攻→击` = 8px e `击→6` = 12px (`eqlabel_land4.png`, zoom `eqlabel_attack_zoom4.png`). Em retrato (240x320, `aspect_mode=1`) o mesmo rodapé ficou com o mesmo espaçamento (`eqlabel_port4.png`, zoom `eqlabel_port_attack_zoom4.png`), sem regressão nos menus/título/HUD. O log de diagnóstico temporário (`HL_DEBUG_GLYPHS`) foi removido. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 78 — Resíduo do rodapé e dos contadores ao abrir 物品详情 (aq)

- **Sintoma (reportado pelo usuário):** no 材料袋, ao abrir o detalhe de um livro de receita, o rodapé da lista (`确定：选项    返回（8）`), os números de quantidade das pilhas (itens com 2+) e o painel de informações da janela anterior continuavam desenhados por cima do diálogo 物品详情 — texto branco fantasma, título duplicado/ilegível.
- **Causa:** `aq_draw_native` era o único painel nativo de menu que não chamava `CjkFont::beginMenuOverlay()`. O grupo de glifos permanecia o da janela anterior (`bf`/`ba`); o `aq` desenhava o próprio texto com `bfOut`/`drawSmooth`, que apenas anexava os glifos ao grupo antigo. No `present`, o overlay redesenhava tanto o texto do diálogo quanto os glifos antigos nas posições originais — o rodapé do `bf` caía dentro do painel e os contadores das células apareciam sobre o ícone do produto.
- **Correção:** `aq_draw_native` inicia um novo grupo (`beginMenuOverlay()`) no topo, antes dos early-returns, como `bf`, `co`, `bp` e os demais painéis nativos. O texto da janela nova passa a substituir o da anterior.
- **Validação (PC):** novo dev `HL_DEBUG_RECIPE=1` injeta um livro de receita (tipo 23, id 0) com quantidade 2 no início da mochila. Fluxo: carregar save → menu → 物品 → livro → 查看详情. Com um gate temporário `HL_NO_AQ_BEGIN` (removido depois): título embaralhado pela sobreposição do título do `bf`, coluna direita do painel de informações como fantasma, `2` da pilha sobre o ícone e rodapé `确定：选项 返回（8）` dentro do diálogo (`aq_ghost_before.png`). Com o `begin`: diálogo limpo, só `返回（8）` no rodapé (`aq_ghost_after.png` em 568x320; `aq_portrait_fixed3.png` em 240x320), e o retorno com 8 redesenha a lista sem resíduo (`aq_portrait_back3.png`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 79 — 套装图鉴 no retrato: seleção com 左/右 e glifo 右 no subset

- **Sintoma (reportado pelo usuário):** no Android em retrato, o guia de conjuntos mostra as cinco abas em uma linha horizontal (风/恐怖/红狮/伯迪奇/幻影), mas a seleção só respondia a 上/下 e o rodapé dizia `上/下 切换套装`.
- **Correção (entrada):** em `ck_input_native`, quando o guia está aberto, a orientação é decidida por `bw.g < 420`. No retrato, ESQUERDA/DIREITA (códigos crus 52/54, ações 2/5) passam a avançar/voltar a seleção; 上/下 continuam aceitos como atalho de teclado/controle. No paisagem a lista é vertical e 上/下 seguem como antes.
- **Correção (texto):** o rodapé do layout compacto virou `左/右 切换套装    返回` (inglês `Left/Right: set    Back`).
- **Fonte:** o subset Noto não tinha o glifo 右 (U+53F3) e o texto saía como `左/?`. O subset foi regenerado com `python tools/build_smooth_font.py` (agora 2020 caracteres, 629.492 B, incluindo 右) e copiado para `assets/fonts/` e `android/app/src/main/assets/fonts/`.
- **Validação (PC, 240x320):** fluxo carregar save → menu → 套装 (índice 6) → FIRE. Seleção inicial 风; dois RIGHT → 红狮 (`setguide_portrait_c.png`); LEFT → 恐怖 (`setguide_portrait_left.png`); rodapé `左/右 切换套装 返回` legível (`setguide_portrait_b.png`). O layout largo (568x320) não foi alterado. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 80 — Tela de seleção de save (存档位) redesenhada

- **Sintoma (reportado pelo usuário):** em 新游戏/继续游戏, o texto `存档位 1` encostava o número no ideograma e o layout de `选择存档位 / 开始新游戏 / 存档位 / 空槽位` parecia apertado; os números não eram suaves.
- **Causa:** `ca.b(Graphics)` desenha o estandarte (imagem `as.var_javax_microedition_lcdui_Image_arr_o[5]`), posiciona o número em `n5+32` usando a medida do pixel font de `com[18]` — em zh "存档位" ocupa 36px, então o dígito invade o ideograma. Slot/Lv/percentual usam `f.a` (bitmap), fora do overlay Noto. Além disso, o cabeçalho desenha `com[17]` com `maxLines=1`, escondendo o trecho `开始新游戏。`.
- **Correção:** o hook `ca.a:(II)V` agora, para modos diferentes de 11, desenha o fundo original sem gravar glifos (`suspendGlyphRecording`) e pinta um painel nativo no estilo dos demais menus:
  - título (modo 10 = primeira parte de `com[17]` = 选择存档位; modo 1 = 继续游戏; modo 4 = com[4]) e subtítulo (segunda parte de com[17] = 开始新游戏。);
  - estandarte dourado `存档位` + número como duas strings suaves separadas por 6px (o número em dourado);
  - cartão do slot: dificuldade (`com[10..12]`, cores de `ax.var_int_arr_b` = amarelo/laranja/vermelho), nome do herói (`/t/hero[slot[1]+1]`), `Lv <slot[2]>` e `完成度 <slot[3]>%`; slot vazio mostra `空槽位`;
  - rodapé `左/右 选择存档位    确定    返回（8）` (en `Left/Right: slot    Confirm    Back (8)`).
  Todos os textos, inclusive os dígitos, passam pelo `CjkFont::drawSmooth` → overlay em resolução nativa. O modo 11 (选择战斗风格) continua no desenho original.
- **Validação (PC):** retrato 240x320 — 继续游戏 com save (`save_slot_new1.png`), 新游戏 com subtítulo (`save_slot_new2.png`), slot vazio 2 (`save_slot_empty.png`); paisagem 568x320 (`save_slot_land.png`). Sem restos do layout antigo (o painel cobre os textos do desenho pequeno). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 81 — Dicas de retorno sem o número da tecla (8)

- **Pedido do usuário:** não usar mais `返回（8）` nos menus. Como o jogo agora é instalado direto no Android/PC (o original era J2ME/Symbian), o número da tecla de sistema não faz sentido para o jogador.
- **Mudanças:** removidas as referências `（8）`/`(8)` de todas as dicas nativas:
  - seleção de save (`ca`): `左/右 选择存档位    确定    返回` (en `Left/Right: slot    Confirm    Back`);
  - rodapé do 物品/材料袋 (`bf`, layout largo): `确定：选项    返回` (en `Confirm: options    Back`) — antes era fixo em chinês;
  - guia de conjuntos no paisagem: `上/下 选择套装    返回` (en `Up/Down: select    Back`); no retrato já era `左/右 切换套装    返回`;
  - detalhe do item de receita (`aq`): `返回` (en `Back`) — antes fixo em chinês.
  O comentário do `aq` que citava `返回（8）` foi atualizado. Teclas de skill (1/3/7/9/0) e dicas de controle da UI de cheats não foram alteradas.
- **Validação (PC):** tela de save em retrato (`save_slot_no8.png`), item detail em 568x320 (`no8_aq.png`), rodapé do 物品 em 568x320 (`no8_bf.png`) e guia de conjuntos em 568x320 (`no8_guide_land.png`) — todos mostram apenas `返回`. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 82 — Inglês: textos misturados e fonte suave (NPC, menus, HUD)

- **Sintoma (reportado pelo usuário):** ao trocar para inglês, vários painéis misturavam chinês e inglês e o texto do jogo (diálogo de NPC, etc.) continuava na fonte bitmap, sem a fonte suave.
- **Causa:** (1) vários rótulos nativos eram literais em chinês sem variante en; (2) os hooks de `bk` (desenho/medição), do diálogo `ae` e do painel `bp` só rodavam em zh (`isZhLanguage()`), então em inglês o texto caía na fonte bitmap `eng12`.
- **Correção:**
  - `bk.a` de 9 args (desenho), `bk.a([B)I`, `a([BI)I`, `a([BII)I` e `a([BIII)I` (paginação) agora passam pelo `CjkFont` em todos os idiomas. O overload de 6 args registra os glifos no overlay em qualquer idioma; a tradução ATK/DEF/Attack/Defense/HP/SP→攻击/防御/... continua exclusiva do zh.
  - `ae` (caixa de diálogo/chat e escolha 是/否) e `bp` (painel 状态 e retrato) agora usam o desenho nativo em todos os idiomas.
  - Rótulos fixos localizados: painel 状态 (`Status/Level/EXP/HP/SP/ATK/DEF/Crit/Dodge/STR/AGI/VIT/WIL/INT/Points`), linha de atributos e rodapé do 装备 (`ATK/DEF/HP`), `特殊：`→`Special: ` no 物品/材料袋 e no detalhe de receita, efeito do conjunto (`Set: Helm + Weapon + Armor, all stats +2`), `掉落：`→`Drops: `, `·商店`→`·Shop`, `无资料`→`No data`, `无材料信息`→`No material info`.
  - No detalhe de receita, o nome do material e o rótulo ficavam colados em inglês (`BladeDrops:`) porque o renderizador suave ignora espaços iniciais de cada string; a folga agora é aplicada no avanço (7px), no mesmo padrão do sufixo `·Shop`.
- **Validação (PC, inglês):** tela de título e menu inicial (`en_title.png`, `en_title_menu.png`), seleção de save (`en_save_slot.png`), menu in-game (`en_inventory.png`), painel 状态 (`en_status.png`), inventário (`en_inventory2.png`), equipamento (`en_equipment.png`), opções de item (`en_options.png`), detalhe de receita (`en_aq2.png`), guia de conjuntos (`en_sets.png`) e diálogo de introdução (`en_intro2.png`) — todos em inglês e com Noto suave. A troca em tempo real zh→en pelo menu 设置 foi validada (`switch_en_settings.png`, `switch_en_after.png`). O chinês foi reconferido no detalhe de receita (`zh_aq_check.png`), sem regressões. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 83 — Diálogos de NPC em inglês após trocar de idioma em jogo

- **Sintoma (reportado pelo usuário):** trocando para inglês, o diálogo dos NPCs continuava em chinês.
- **Causa raiz 1:** `Platform::reloadLanguage` localizava o mapa atual por `u "h:I"`, campo que não existe (u.h é `B`). `curMapId` ficava -1 e o bloco que recarrega o nome do mapa e o array de diálogos (`ah.d`) nunca rodava. Corrigido para `u.h:B`.
- **Causa raiz 2:** mesmo com `h:B`, depois da transição de mapa `u.h` fica `-1`; o id real está na instância do mapa (`u.var_ah_a` → `ah.b:B`, recebido no construtor `ah(B)`). O reload agora lê `ah.b:B` e usa `u.h` só como fallback.
- **Efeito:** ao trocar o idioma no menu 设置 (ou pelo novo dev `HL_DEV_LANG="frame:en|zh"`), o nome do mapa e os 48 diálogos do mapa ativo são recarregados do arquivo `m/m/NN.m` no idioma escolhido; o array `ah.d` é atualizado no lugar, então o texto dos NPCs passa a sair em inglês (e com a fonte suave, Sessão 82).
- **Validação (PC):** `HL_DEV_WARP="1350:6:13:7:4"` leva ao aldeão do East Inn 1F; diálogo em chinês antes da troca (`switch_npc_zh.png`) e em inglês depois de `HL_DEV_LANG="1500:en"` (`switch_npc_final.png`, "[Villager] Judging by your look, you are a mercenary, aren..."). O reload registrou mapa 6 / 5626 bytes / 48 diálogos (logs temporários removidos). O dev `HL_DEV_LANG` permanece (só em builds `HL_DEV_SCREENSHOTS`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 84 — Nomes de itens em inglês após a troca de idioma

- **Sintoma (reportado pelo usuário):** no idioma inglês, a janela de item continuava mostrando o nome em chinês (tanto ao trocar zh→en quanto em execuções iniciadas em inglês).
- **Causa:** os painéis nativos (物品/材料袋/物品详情) usam `bfItemMeta`, que guarda nome/descrição dos itens num cache C++ (`s_itemMeta`, chave tipo<<8|id). O cache era preenchido no idioma da primeira consulta e nunca descartado; o `reloadLanguage` atualizava os objetos `cp` vivos, mas os painéis sobrescreviam `v.name` com o nome do cache antigo. O mesmo valia para `s_recipeCache` (nome da receita), `s_matSources` (monstros de enm/enm, localizados) e `s_guideSources` (fontes do guia).
- **Correção:** cada acessor (`bfItemMeta`, `bfRecipeData`, `matSource`, `guideItemSource`) guarda o idioma da última carga e limpa seu cache quando `Platform::getCurrentLanguage()` muda. Assim a próxima abertura/redesenho lê os arquivos `/itm`, `/enm/enm` e `/m/m` do idioma ativo.
- **Validação (PC):** com `HL_DEBUG_RECIPE=1`, inventário aberto em zh, troca para en via `HL_DEV_LANG="1750:en"`, fechar e reabrir: opções "View Details/Discard" e detalhe "Heavy Blade / Recipe Book - Rare / LV 13 ATK 41 / Trainee / Blade Drops: · Shop / Steel Drops: Moon Bear / Polishing Powder Drops: · Shop" em inglês (`en_item_after_switch.png`, `en_item_aq_after_switch.png`). A execução iniciada já em inglês continua correta. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 85 — Indicador # SKIP maior e no canto inferior direito

- **Pedido do usuário:** o `# SKIP` das cenas/diálogos de NPC estava pequeno e no meio da caixa; deveria ficar maior e no canto inferior direito.
- **Origem:** o sprite é `as.var_javax_microedition_lcdui_Image_l` (imagem 13 de `/img/glb_0`), desenhado apenas em `ae.a(Graphics)` na posição `(bw.g-30, bw.h-7-27)` — pequeno e acima da borda inferior.
- **Implementação:** o native `Graphics.drawImage` agora reconhece esse ponteiro de imagem (cache único; a imagem só é usada nesse ponto do bytecode) e redesenha o sprite 2x ancorado no canto inferior direito da tela/caixa (margens de 4px à direita e 3px embaixo), ignorando a posição pedida pelo bytecode. A caixa de diálogo ganhou 10px de altura (`aeDialogLayout`: `2*lineH+28` em vez de `+18`) para reservar a faixa inferior, evitando que o indicador encoste na segunda linha de texto.
- **Validação (PC):** diálogo do aldeão do East Inn 1F em retrato (`skip_big_zh2.png`) e em 568x320 (`skip_big_land.png`): `# SKIP` 2x, na faixa inferior direita da caixa, sem sobrepor o texto. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 86 — Inglês: "Camera Movement" encostando em "ON" no menu 系统→选项

- **Sintoma (reportado pelo usuário):** no retrato Android, em inglês, o rótulo "Camera Movement" da tela 系统→选项 (menu `l` in-game) encostava/sobrepunha o valor "ON" à direita.
- **Causa:** o painel nativo do menu de opções in-game desenha rótulos e valores em 18px; em inglês "Camera Movement" mede 160px e o valor "ON" (26px) começa em ~180px (painel de 220px), invadindo o rótulo. O layout em chinês (镜头移动, 48px) cabia.
- **Correção:** `l_draw_native` agora calcula primeiro o valor (largura/alinhamento à direita) e reduz o rótulo, de 18px até 11px, só quando ele não cabe entre a coluna esquerda e o valor. O valor continua em 18px. O menu de título (não-pause) não foi alterado (usa 12px e cabe).
- **Validação (PC, 240x320, inglês):** 系统→选项 mostra "Camera Movement" em corpo menor e "ON" separado, sem sobreposição; os demais rótulos (Sound/BGM/SFX/Game Speed/Language/FPS/Aspect/Cloud/Update/Cheats) permanecem em 18px (`en_options_menu.png`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 87 — Rodapé ATK/DEF do 装备 desenhado duas vezes (fantasma)

- **Sintoma (reportado pelo usuário):** no menu 装备 em inglês, o `ATK` (ou `DEF`) do rodapé aparecia duas vezes, com um "A" fantasma deslocado à esquerda.
- **Causa:** `co_draw_native` executa o desenho original (que grava `ATKxx`/`DEFxx` via `bk.a` de 6 args no overlay, com a transformação de escala) e depois desenha o rodapé nativo ("ATK 6") com `drawSmooth` no MESMO grupo de overlay. O retângulo preto cobria só o framebuffer; os glifos antigos continuavam no overlay. A tentativa de apagá-los por retângulo falhava porque a posição real do texto do bytecode não coincide com a posição calculada (a centralização usa outra métrica), deixando o primeiro "A" visível.
- **Correção:** novo flag `s_suppressAtkDefText`, ativado apenas em volta do `invokeClassOriginal` do `co`; em `bk_draw6_native`, quando o flag está ligado, strings que começam com `ATK`/`DEF` são ignoradas (não desenham nem gravam). O rodapé nativo passa a ser a única cópia. O retângulo de cobertura também foi corrigido para ficar centrado no centro real do texto original (`right ± ow/2 + 4`). A API temporária de apagar glifos e os logs de diagnóstico foram removidos.
- **Validação (PC, inglês):** equipando a espada injetada, o menu 装备 mostra `Twohand Sword / Refine Level 0/5    ATK 6` uma única vez (`co_footer_fixed.png`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 88 — Nomes dos soros de evolução: （W）/（B）/（R） → （白）/（黑）/（红）

- **Pedido do usuário:** no chinês, `动物进化血清（W）` deveria ser `动物进化血清（白）`; W/B/R são as iniciais de White/Black/Red.
- **Dados:** os três nomes ficam em `assets/lang/zh/itm/22` (registros tipo 22, ids 0..2). As descrições já usavam `（白色）`, `（黑）`, `（红色）`.
- **Correção:** nomes trocados para `动物进化血清（白）`, `（黑）` e `（红）`. Como cada ideograma UTF-8 ocupa 3 bytes (antes W/B/R ocupavam 1), os comprimentos de nome e de registro (2 bytes big-endian) foram recalculados e o arquivo regravado (264 → 270 bytes). A cópia Android (`android/app/src/main/assets/lang/zh/itm/22`) foi atualizada; os assets dos builds também.
- **Validação (PC, zh):** inventário com o soro injetado (hook dev temporário, removido) mostra `动物进化血清（白）` e a descrição existente (`zh_serum_name2.png`). Glifos 白/黑/红 já estavam no subset Noto. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 89 — Ouro (moeda do bolso) legível na loja (retrato)

- **Sintoma (reportado pelo usuário):** no diálogo de compra, o ouro do jogador (ícone da moeda + número) usava a fonte bitmap minúscula; com valores na casa dos milhares/dezenas de milhares os dígitos ficavam espremidos e ilegíveis.
- **Causa:** `g.c(Graphics,int,int,int)` desenha o ouro com `f.a` (dígitos bitmap de ~7px, avanço ~3px), fora do pipeline de texto suave. O valor `u.f` não passa por `bk`.
- **Correção:** novo hook nativo para `g.c:(Ljavax/microedition/lcdui/Graphics;III)V`. Ele desenha o ícone (`as.b:Image`) com a borda direita em `x - largura` e o valor com `CjkFont::draw` em 12 unidades nativas; sob a transformação de escala do diálogo (uiScale), os glifos entram no overlay em Noto, no mesmo tamanho do texto ao redor. Vale para compra (`k`), venda (`aw`), criação (`bi`) e depósito (`aa`), que usam o mesmo método.
- **Armadilha (registrada):** em método de instância, o native recebe `this` em `args[0]`; o `Graphics` é `args[1]`, x `args[2]`, y `args[3]`, valor `args[4]`. A primeira versão usava os índices de método estático e caía no `invokeClassOriginal`, sem efeito.
- **Validação (PC, zh, retrato):** loja `k` do comerciante (dev `HL_DEV_SERVICE=1400:17`): ouro `0` e, com override dev temporário, `45678` — cinco dígitos legíveis no canto inferior direito, sem amontoar (`shop_gold_big.png`, `shop_gold_45678.png`). Overrides/logs de diagnóstico removidos. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 90 — Nomes das bestas em inglês no menu BEAST

- **Sintoma (reportado pelo usuário):** no idioma inglês o menu BEAST ainda mostrava nomes em chinês (幼崽, 天使...).
- **Causa:** os nomes das bestas são copiados de `/b/b.bdf` para o campo `i:[B` de cada instância `cg` na criação. O `reloadLanguage` trocava os textos do jogo e do mapa, mas não atualizava essas cópias — as bestas já capturadas continuavam com os bytes do idioma anterior. (Em inglês o `b/b.bdf` cai no arquivo original, que tem Kid/Angel/Demon; `assets/lang/en/b` não existe.)
- **Correção:** nova etapa 2.1 do `reloadLanguage`: lê `b/b.bdf` do idioma ativo, percorre as 35 entradas (tabela de ids no offset 13, tabela de offsets do nome no offset 83, ambos 2 bytes big-endian), e atualiza `cg.i:[B` de todas as instâncias vivas com o nome correspondente (tamanho + bytes UTF-8). Os demais campos do registro de besta são binários.
- **Validação (PC, zh→en em jogo):** menu BEAST aberto em zh mostra 幼崽 (`beast_zh.png`); após `HL_DEV_LANG` en e redraw, mostra `Kid`, `BEAST`, `EMPTY` (`beast_en_after_switch.png`). `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 91 — Resíduo do painel 存档位 ao entrar no 本地仓库

- **Sintoma (reportado pelo usuário):** desde o redesenho da tela de seleção de save, ao entrar no 本地仓库 (título → 本地仓库 → confirmar personagem) os textos do painel de seleção (`本地仓库`, `存档位 N`, dificuldade, nome do herói) continuavam desenhados por cima da tela do armazém (`cl`: título 本地仓库 + itens 金币/物品).
- **Causa:** ao confirmar, `ca.a:(BB)V` cria a sessão `cl` como filho de `ca` e `g.b(int)` marca `e = true` na cadeia; no paint seguinte o `g.void_c` redesenha o `ca` (pai) **antes** do filho. O `ca_draw_native` redesenhava o painel nativo e gravava os textos no overlay de menu (`beginMenuOverlay` + `drawSmooth`); em seguida o `cl` desenhava os próprios textos no **mesmo grupo**, e o `present` redesenhava ambos — os glifos do painel ficavam sobre a tela do armazém. O `clearScreenGlyphs()` do `ca_input_native` não resolvia porque roda antes do paint que re-registra o painel.
- **Correção:** em `ca_draw_native`, depois de `caDrawSlotPanel`, se o campo herdado `g.b:Lg;` aponta para uma instância de `cl`, chama-se `CjkFont::beginMenuOverlay()` de novo. Isso descarta os glifos do painel (que é só fundo, coberto pelo `cl`, pois `g.a(Graphics)` limpa a tela inteira) e deixa o grupo limpo para o `cl` gravar os seus. Diálogos `ba`/`bx` continuam como antes: o painel permanece visível atrás da janela modal.
- **Validação (PC, zh, 568x320):** `HL_KEYSCRIPT="700:53,800:54,850:54,900:54,950:53,1000:53"` (FIRE inicial para sair do logo, RIGHT×3 até 本地仓库, FIRE para o ca modo 4, FIRE para confirmar) + `HL_NO_AUTOFIRE=1 HL_NO_FRAME_PACER=1`, com o save em `build_shot/assets/rms`. Antes: captura do desktop mostrava `本地仓库/存档位 1/普通/狂战士` sobre o menu 金币/物品 do armazém (`warehouse_cap2.png`). Depois: só `本地仓库` e `金币/物品`, sem resíduo (`warehouse_fix.png`). A tela de seleção de save (modos 0/1/10, sem filho) não mudou. `build` e `build_shot` recompilados. APK Android recompilado a pedido do usuário (19:11): `dist_android/` arm64 11.943.672 B, armeabi-v7a 11.762.033 B, universal 13.260.587 B, versão 0.2.18 (code 19), assinatura c3c22672…a5f94 e `libmain.so` novos confirmados.

## Sessão 92 — Piscada no menu do armazém local e aba 网络→本地

- **Sintomas (reportados pelo usuário, no APK):**
  1. No menu do armazém (`cl`), segurar DOWN para passar de 金币 para 物品 faz o texto piscar.
  2. Na tela de itens do armazém, as abas aparecem como 网络 / 单人; deveriam ser 本地 / 单人 (o armazém é local).
- **Causa da piscada:** nem `cl` nem as telas de itens/ouro (`a`/`aa`) chamavam `CjkFont::beginMenuOverlay()` no desenho. O texto gravado na entrada ficava no grupo `Menu` (persistente). A cada tecla que redesenha a tela, o `resetScreenGlyphs()` do quadro põe a gravação no grupo `World` (transitório, limpo ao início do quadro seguinte), então o texto novo era registrado fora do grupo persistente: num quadro apareciam o texto antigo (Menu) + o novo (World) desenhados duas vezes, no seguinte só o antigo — a piscada ao segurar a direção. O problema é o mesmo padrão já corrigido nos demais painéis nativos.
- **Correção da piscada:** novos hooks `cl.a:(II)V`, `a.a:(II)V` e `aa.a:(II)V` (em `natives.cpp`) chamam `CjkFont::beginMenuOverlay()` e executam o desenho original. Cada redesenho substitui o grupo inteiro, como em `bf`/`co`/`ck`.
- **Correção da aba:** `r.var_e_a` é `/t/nt`; a tela `a` desenha as abas com `nt[11]` e `nt[12]` (`a.java:151`) e a tela de ouro `aa` idem (`aa.java:55/58`). `nt[11]` era 网络/Network; agora é 本地/Local (zh e en). Para manter o inglês coerente, `com[4]` e `gm[60]` (título do menu e do armazém) passaram de "Network Storage" para "Local Storage" em `assets/lang/en`. Arquivos TDF regravados com prefixo de tamanho BE16 e espelhados em `android/app/src/main/assets/lang/`.
- **Validação (PC, zh, 568x320, build_shot):** fluxo `HL_KEYSCRIPT="700:53,800:54,850:54,900:54,950:53,1000:53,1300:56,1400:53,1600:52"`. Contagem de glifos por quadro (log temporário, removido): no menu do armazém, quadros 1290/1301/1320 (DOWN em 1300) ficam `menu=8 world=0 hud=0` — o texto persiste no grupo certo e nenhuma cópia transitória é criada; captura `flicker_cap.png` mostra 金币/物品 com 物品 selecionado, sem duplicação. Na tela de itens, 1580 `menu=8 world=0`; após LEFT em 1600, 1601/1620 `menu=4 world=0` (só as 4 letras das abas, sem resíduo) e a captura `items_cap.png` mostra as abas `本地` e `单人`. `build` e `build_shot` recompilados. APK Android recompilado a pedido do usuário (19:21): `dist_android/` arm64 11.943.852 B, armeabi-v7a 11.762.202 B, universal 13.260.930 B; `nt.tdf` zh/en e títulos en "Local Storage" confirmados dentro dos APKs; assinatura c3c22672…a5f94.

## Sessão 93 — Menu 设置 do título com fonte única (rótulos e valores suaves)

- **Sintoma (reportado pelo usuário):** ao entrar em 设置 pelo menu de título, as fontes continuavam "desbalanceadas": rótulos (声音/背景音乐/音效/游戏速度/镜头移动/语言/FPS/画面/云端/更新/作弊 e o título 设置) saíam no pixel font 12px, enquanto os valores (开/中文/English/30/16:9/Google...) já saíam no Noto suave do overlay de resolução nativa.
- **Causa:** o overload de 5 args de `bk` (`a:(Ljavax/microedition/lcdui/Graphics;II[BI)V`, usado pelos rótulos) delegava ao de 9 args, que desenha o pixel font direto no framebuffer; só o overload de 6 args (usado pelos valores) tinha hook nativo e registrava os glifos no overlay. A mesma tela misturava os dois caminhos.
- **Correção:** novo hook `bk.a:(Ljavax/microedition/lcdui/Graphics;II[BI)V` → `bk_draw5_native`. Quando a gravação do grupo Menu está ativa (`CjkFont::menuGlyphRecording()`), o Graphics é a tela e `uiScale == 1`, ele registra os glifos via `recordPixelGlyphs` (mantém avanços/layout do pixel font, cor corrente e códigos `@ | $ { } ' ;`); nos demais casos (imagens, janelas escaladas, Switch TATE) executa o bytecode original. Assim rótulos, título e o texto "关闭/Off" do volume (desenhado por `l.e`) entram no mesmo overlay Noto dos valores.
- **Escopo:** restrito ao grupo Menu. HUD/mapa continuam no caminho anterior para não introduzir fantasmas em textos que são cobertos por painéis; a verificação de fundo (`checkBg`) já existe para World/Hud, mas o risco não compensava nesta correção.
- **Validação (PC, zh e en, 240x320 e 568x320):** antes, rótulos pixelados e valores suaves (`title_settings_zoom.png`); depois, todos os textos em Noto (`title_settings_zoom2.png`, `cap_settings_wide.png`, `cap_settings_en.png`). Retorno ao menu de título sem resíduo (`cap_backtitle.png`); menu in-game 系统→选项 (`cap_gameoptions.png`) e tela de save sem regressões. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 94 — PC: teclas do teclado no lugar dos números do J2ME (HUD e ajuda)

- **Pedido do usuário:** no PC, as dicas mostravam as teclas do keypad J2ME (1/3/7/9/0 no HUD e, na página 基本控制 da ajuda, 2/4/6/8, 5, 1/3/7/9, 0, #, *, R); deveriam mostrar as teclas reais do teclado (J, K, L, U, O, I...).
- **HUD (`bd.d`):** os rótulos dos 4 slots de skill agora saem como U/O/K/L e o slot de poção como T (trocar) e R (usar) no desktop. As letras usam glifo branco 5x5 num badge roxo 7x7 (0x3F1F3F), no mesmo estilo dos dígitos do `f.a`. Android e Switch mantêm 1/3/7/9/#/0 (botões virtuais/controle). **Armadilha:** o contador da poção usa `f.a`, que restaura o clip para `bw.h-26` (294); as etiquetas ficam em `labelY=305` e sumiam até repor o clip cheio antes de desenhá-las.
- **Ajuda (`ai`):** a página 基本控制 vem de `/t/help.tdf` (entrada 8) com as teclas J2ME. Novo hook `ai.a:(B)V` → `patchPcHelpControls` (só desktop) substitui a entrada 8 da tabela `as.h` por um texto PC em zh/en antes de executar o original, e o próprio `ai` recalcula a paginação. Texto: W/A/S/D ou setas; J (ação/confirmar); U/O/K/L (skills); R (poção); T (trocar poção); M (mapa); Esc/I (menu). Android/Switch continuam com o texto original.
- **Armadilha de C++ registrada:** `"\xEF\xBC\x9AEsc/I"` engole o `E` (dígito hex) no escape `\x9A` — a primeira versão mostrou `菜单? sc/I`. Solução: literais adjacentes `"...\x9A" "Esc/I"`.
- **Validação (PC, zh e en):** HUD com U/O/K/L + T/R em 568x320 (`cap_hud_pc2.png`; zoom `hud_pc_zoom2.png`) e em 240x320 (`cap_hud_portrait2.png`; no retrato o slot tem 17px, então o T e o R são aproximados para caber lado a lado). Ajuda 基本控制 páginas 1/2 em zh (`cap_help_pc.png`, `cap_help_pc4.png`, retrato em `cap_help_portrait.png`) e em en (`cap_help_en.png`, `cap_help_en2.png`), com contador 1/2 e 2/2 correto. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário; mudança é exclusiva do desktop).

## Sessão 95 — Armazém local: resíduo da descrição, ouro maior e revisão de bugs

- **Sintomas (reportados pelo usuário):**
  1. Na tela 物品 do armazém local, a descrição do item transbordava o painel preto para o corpo marrom e deixava um "fantasma"/resíduo de quadros anteriores.
  2. O saldo de ouro (tela 金币) usava dígitos de 12px, pequenos demais.
  3. Pedido de revisão do código do armazém local.
- **Causa do resíduo:** `a.void_a` preenche um painel preto de 96px, mas o detalhe (`g.a`) desenha a descrição com `clip` de 150px e `maxWidth` 140 — o texto vazava para o marrom, que nunca era limpo; o 9-arg de `bk` ainda desenhava o pixel font no framebuffer. Na troca de itens, sobravam pixels antigos.
- **Correção da tela 物品:** `a_draw_native` agora, para itens comuns (não equipamento), cobre a área de detalhes com um painel preto de 147x89 (até a margem interna da janela de 190px) e redesenha abas 本地/单人, nome, preço e descrição em Noto, com quebra via `CjkFont::pageLength` e clip próprio; desenha também uma barra de rolagem. Equipamentos continuam com o painel original (ATK/DEF/bônus já cabem). O segundo `beginMenuOverlay` descarta os glifos do desenho antigo (abas/nome/preço) antes de registrar o painel novo.
- **Ouro maior:** `g_gold_native` detecta o chamador `aa` e usa 16px em Noto (overlay) com o ícone da moeda deslocado 14px à esquerda; o eixo Y foi ajustado para os dígitos caberem na barra preta de 14px (desenho em `y-5`, ícone em `y-3`).
- **Revisão do código (`local_net.cpp`) e correções:**
  - Arquivo `heroes_warehouse.bin` corrompido/legado com mais de 100 itens ou blobs vazios podia estourar o contador de 1 byte e desalinhar os índices cliente/servidor. Agora o load ignora blobs vazios, trunca para 100 e regrava; o save remove blobs inválidos antes de gravar a contagem.
  - `heroes_gold.bin` truncado/corrompido não era validado; agora exige 4 bytes e limita o saldo a [0, 999999999].
  - Pedido de guardar (op 19) vazio/truncado e transferência de ouro (op 20) curta não respondiam e podiam travar a sessão; agora respondem falha.
  - **Bug de UI:** o modal de sucesso ("processamento concluído") é dispensado, mas a tela `aa`/`a` não era marcada para redesenho — o saldo/itens atualizados só apareciam após outra tecla. Novo `forceActiveMenuRedraw` marca `g.d/g.e` do filho ativo da sessão em `R_netStatus` (msg 9).
- **Validação (PC, zh):** item comum com descrição longa sem vazamento (`wh_fix_item.png`), troca para equipamento mantém o painel original (`wh_fix_item2.png`); ouro maior (`wh_fix_gold2.png`); depósito de 100 atualiza na hora 34→134 e o personagem 253526→253426 (`wh_gold_transfer2.png`, log "guardar 100 -> ok"). Dados de teste do armazém restaurados ao estado original. `build` e `build_shot` recompilados. APK Android não recompilado (regra do usuário).

## Sessão 96 — Vídeo de评测 v2 (legendas sem sobreposição, movimento e BGM)

- **Pedido do usuário:** o vídeo de 5 minutos publicado tinha as legendas da narração sobrepostas ao diálogo do jogo e era estático/pouco profissional; refazer reutilizando o texto/narração.
- **Layout novo:** área de jogo 1728x972 em (96,18), moldura dourada, faixa de legenda dedicada de 990 a 1058 (abaixo do jogo) e barra inferior. A legenda queimada (SRT) usa `FontSize=7`/`MarginV=12`: todas as 36 falas cabem em uma linha (a maior tem 1883px a 28px; a 26px fica com margem) e nunca invadem o quadro do jogo. O diálogo interno do jogo continua visível dentro da moldura.
- **Movimento e estrutura:** clipes com push-in/pan lento; menus estáveis viram stills 1920x1080 com Ken Burns; selos de capítulo (01..05 + 序章), capa de abertura com zoom/fade alpha (qtrle) e endcard com download/like. BGM: track01 do jogo renderizado offline com TinySoundFont (`tools/render_midi.cpp`) e mixado a -18 dB sob a narração original (云希), reutilizada do vídeo antigo.
- **Armadilhas registradas:**
  1. A "sombra" da moldura era um retângulo preto semitransparente sobre **toda** a área do jogo, escurecendo capa e gameplay em ~50%. Agora a sombra é desenhada só nas quatro faixas externas à moldura (e o interior é limpo após o blur).
  2. Ao mudar a lista de cenas, os MP4s em cache de `work/v2/shots` não são invalidados: um still novo em um índice antigo pode reaproveitar o vídeo anterior. Apagar os shots afetados (e `frame_video.mp4`) ao alterar o plano.
  3. O clipe antigo `clip_warehouse` mostrava o bug antigo da tela de ouro ("设定数量。" sobreposto). Foi substituído pelos stills corrigidos `wh_fix_item_1920.png`/`wh_fix_gold2_1920.png` (recorte 16:9 do cliente, sem barra de título).
- **Validação:** 1080p 30fps, 4:58.20, 1920x1080; quadros conferidos na capa (1s), diálogo (78s), fala longa (101s), armazém corrigido (160/168s), opções (236s) e endcard (285s). Áudio mean -19.5 dB / pico -1.5 dB, sem clipping. Saídas: `Heroes_Lore_2_评测_v2_1080p.mp4` (70,9 MB) e `_720p.mp4` (42,8 MB); pipeline em `video_out/tools/make_review_v2.py`.

## Sessão 97 — Android: Cloud Save não atualizava backup existente (PATCH recusado)

- **Sintoma (reportado pelo usuário):** no Android, com a conta Google conectada via Device Flow, o botão ENVIAR BACKUP falhava; o PC enviava/restaurava normalmente, mas o Android não conseguia atualizar o backup no Google Drive (interoperabilidade PC ↔ Android quebrada).
- **Causa:** o envio de um backup já existente usa `PATCH` (`/upload/drive/v3/files/{id}?uploadType=media` + o PATCH de metadados). O `HttpURLConnection` do Android aceita apenas GET/POST/HEAD/OPTIONS/PUT/DELETE/TRACE e lança `ProtocolException: Invalid HTTP method: PATCH` antes de qualquer conexão; `SDLActivity.httpExecute` devolvia `"0\nInvalid HTTP method: PATCH"` e o jogo exibia `Falha ao enviar backup (0)`. Como o arquivo normalmente já existe (criado pelo PC), todo upload feito no Android caía nesse ramo.
- **Correção:**
  1. `android/app/src/main/java/org/libsdl/app/SDLActivity.java` — `httpExecute` tenta o método original e, quando o Android recusa `PATCH`, reenvia como `POST` com `X-HTTP-Method-Override: PATCH` (tunelamento documentado pelo Google Drive API para clientes sem PATCH).
  2. `src/platform/cloud_save.cpp` — fallback no envio: se o PATCH falhar com status 0/404/405/410/501 (método indisponível ou arquivo removido do Drive), o backup é recriado via `files.create` multipart (mesma metadata: nome, descrição e pasta) e o arquivo antigo é apagado com `DELETE`, sem deixar duplicata homônima.
- **Validação:** `cmake --build build` (PC) sem erros e execução de 6 s OK. APK Android recompilado a pedido do usuário (2026-12-14 15:53): `classes.dex` contém `X-HTTP-Method-Override` e `libmain.so` (arm64 e armeabi-v7a) contém o literal do fallback do Cloud Save; `dist_android/` atualizado (arm64 11.948.215 B, armeabi-v7a 11.766.382 B, universal 13.269.364 B), versão 0.2.18 (code 19), assinatura c3c22672…a5f94. **Confirmado pelo usuário (2026-12-14): o upload para o Google Drive pelo Android passou a funcionar com este APK.**

## Sessão 98 — PC: CONNECT do Cloud Save "sem reação" (proxy WinHTTP + status escondido)

- **Sintoma (reportado pelo usuário):** no PC, clicar com o mouse no botão CONNECT do modal Google Drive – Cloud Save não produzia nenhuma reação visível.
- **Diagnóstico:**
  1. O clique chegava e acertava o botão (confirmado com log temporário em `CloudSave::handleClick`); o estado ia para `ERROR_NOTIFICATION`, mas esse estado desenha o mesmo layout do desconectado e a linha de status era desenhada **atrás dos botões** — o erro ficava invisível e o clique parecia morto.
  2. O erro real era status 0: o WinHTTP abria a sessão com `WINHTTP_ACCESS_TYPE_DEFAULT_PROXY`, que usa só a configuração do WinHTTP (`netsh winhttp` = acesso direto) e **ignora o proxy do sistema/WinINet** (neste PC `127.0.0.1:7890`, o mesmo do navegador). Teste externo: `curl` direto falhava (`http=000`) e via proxy retornava 200 com o device code.
- **Correção:**
  - `winHttpRequest` agora lê o proxy do usuário com `WinHttpGetIEProxyConfigForCurrentUser` e refaz a sessão com `WINHTTP_ACCESS_TYPE_NAMED_PROXY`; se o proxy falhar (status 0), tenta conexão direta. Só no Windows — Switch/Linux usam libcurl e Android usa `HttpURLConnection` (que já herdam o proxy do sistema).
  - Layout do estado desconectado/erro: `neededH` passou a reservar a linha de status (card + status + folga acima dos botões); o texto deixou de ser coberto pela barra de botões.
  - O link `https://www.google.com/device` virou clicável (`s_urlRect` + `SDL_OpenURL`), abrindo o navegador padrão; inclui log `[CloudSave] Abrindo navegador: ...`.
  - Logs de diagnóstico: falha do `/device/code` (status + corpo), erro fatal do polling, falha de upload.
  - Coordenadas de mouse dos modais passam por `mouseToRenderCoords` (espaço da janela → pixels do renderer). No Windows sem HiDPI é identidade; cobre telas DPI/Retina em que `SDL_GetWindowSize` ≠ `SDL_GetRendererOutputSize`.
- **Dev:** novo hook `HL_DEBUG_CLOUD=<frame>` (somente `HL_DEV_SCREENSHOTS`) abre o modal sem navegar pelos menus.
- **Validação (PC, build_shot, janela lógica 960x540 / cliente físico 1680x945, escala 175%):** clique de mouse em CONNECT inicia o Device Flow; com o proxy do sistema a tela mostra a URL e o código (ex.: `LBM-DPP-GHFX`); clique no link registra `[CloudSave] Abrindo navegador: https://www.google.com/device`. Antes da correção a requisição falhava direto (status 0). `build` e `build_shot` recompilados. APK Android não recompilado após esta correção (regra do usuário).

## Sessão 99 — Kit inicial de personagem novo (5x99 Poções Avançadas + 10.000 de ouro)

- **Pedido do usuário:** todo personagem recém-criado deve nascer com 5 pilhas de 99 Poções Avançadas (高级药水) e 10.000 de ouro, no PC e no Android.
- **Ponto de injeção:** `u.q:()V` (private, chamado apenas por `u.x()`, o inicializador de novo jogo). O bytecode original grava `var_int_f = n.h ? 999999999 : 0` e chama `var_ci_a.d()` (arma inicial + Material Bag). O carregamento de save (`u.a(boolean)`) não passa por `q()`, então personagens existentes não recebem os itens.
- **Implementação (`src/vm/natives.cpp`):** hook `u.q:()V` → `u_newgame_starter_native`: executa o bytecode original via `invokeClassOriginal` e depois:
  - grava `u.f:I = 10000` (campo estático do ouro, o mesmo usado pelo cheat e pela loja);
  - lê `u.a:Lci;` (inventário) e adiciona 5 itens com `cp.a:(BBZZ)Lcp;` (tipo 25 = Poção Avançada/高级药水, id 0) + `ci.a:(Lcp;I)Z` com quantidade 99. O tipo 25 faz parte de `ci.j = {24,25,26}` (a HUD já o reconhece e o ciclo `#` funciona).
  - criação protegida por `try/catch (JavaThrow&)`, com log em caso de asset ausente.
- **Verificação:** fluxo de novo jogo via `HL_KEYSCRIPT` (logo → título → LEFT → 新游戏 → slot 3 → FIRE → classe → FIRE). Log: `[Starter] Novo personagem: 5 pilhas, ouro=10000, inventario=7 itens, pocoes(tipo25)=495` (7 = arma + Material Bag + 5 pilhas). Na jogabilidade a HUD mostra o ícone da Poção Avançada com 99 no slot de poção. Save dev restaurado após o teste.
- **Bugs revisados:** `ci.a(cp,int)` respeita a capacidade (28 no momento de `q()`, 63 após `ensureInventorySizes`); 5 pilhas ocupam 5 slots (2+5=7 < 28); a soma `ci.a(BB)I` confirma 495; `q()` não roda ao carregar save; criação protegida contra exceção de asset; sem duplicação (só o fluxo de novo jogo).
- **Builds:** `build`/`build_shot` recompilados; APK Android recompilado (2026-12-14 16:22) com os três APKs em `dist_android/`, versão 0.2.18 (code 19), assinatura c3c22672…a5f94; literal `[Starter]` presente nos dois `libmain.so` e `X-HTTP-Method-Override` no dex.

## Sessão 100 — Pacote Windows ZIP enxuto (remoção de 19 DLLs desnecessárias)

- **Pedido do usuário:** empacotar a versão PC em ZIP e remover as DLLs desnecessárias.
- **Diagnóstico:** o `build/` tinha 26 DLLs e, à primeira vista, `SDL3.dll`, `libfluidsynth-3.dll`, `libportaudio.dll`, `libreadline8.dll`, `libtermcap-0.dll`, `libgomp-1.dll`, `libsndfile-1.dll`, `libFLAC.dll`, `libmpg123-0.dll`, `libmp3lame-0.dll`, `libvorbis*.dll`, `libogg-0.dll`, `libopus*.dll`, `libwavpack-1.dll`, `libxmp.dll`, `libgme.dll`, `libz-1.dll` pareciam sobrar. Porém o `SDL2_mixer.dll` do MSYS2 (2.8.2) importa todos esses codecs no **load-time** (`Delay Import Directory` vazio): sem qualquer um deles o Windows nem inicia o processo. Confirmado com `objdump -p` (fecho recursivo = 26/26) e em runtime (`Get-Process ... Modules` = 26/26 carregadas). O `SDL2.dll` do MSYS2 é o **sdl2-compat** e carrega `SDL3.dll` dinamicamente (`LoadLibrary`); `SDL3.dll` importa `libiconv-2.dll`.
- **Solução (`tools/package_windows.py`):** o jogo só usa WAV (`Mix_LoadWAV_RW`) e MIDI (`Mix_LoadMUS_RW`, com fallback TinySoundFont); todos os 29 arquivos de `assets/snd/` são WAV (11) ou MIDI (18). O script compila `third_party/SDL2_mixer` (2.8.0) em `build/sdl2_mixer_min/` com `-DSDL2MIXER_VENDORED=ON -DSDL2MIXER_OPUS=OFF -DSDL2MIXER_MOD=OFF -DSDL2MIXER_WAVPACK=OFF -DSDL2MIXER_GME=OFF -DSDL2MIXER_CMD=OFF`, usando decodificadores embutidos (dr_flac, minimp3, stb_vorbis, Timidity + MIDI nativo WinMM). A DLL gerada (494 KB) importa apenas `SDL2.dll` + DLLs do sistema (nem `libgcc`/`libwinpthread`), ABI compatível com o `.exe` (ligado contra a import lib do SDL2_mixer do sistema).
- **Conjunto final (7 DLLs):** `SDL2.dll`, `SDL2_mixer.dll` (mínimo), `SDL3.dll`, `libiconv-2.dll`, `libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll`. Nenhuma DLL de codec externo.
- **Layout do ZIP (`heroes_lore_2_windows_x64.zip`, raiz do repo):** plano na raiz (`heroes_lore_2.exe`, DLLs, `assets/`), igual ao CI e ao esperado pelo auto-updater OTA (`extractDir/heroes_lore_2.exe`, `extractDir/assets`, `extractDir/*.dll`). Excluídos: `assets/rms` (saves/armazém/ouro do dev), `hl_settings.ini`, `heroes_lore_2.log`, `cloud_auth.json`, `assets/heroes_lore_2_icon_1024.png` e `assets/icon.png` (não lidos em runtime; o ícone da janela é `ui/app_icon.rgba` e o `.ico` está no `.exe`).
- **Fallback:** se `third_party/SDL2_mixer` ou o toolchain MSYS2 não existirem, o script copia todas as `build/*.dll` (as 26) para não gerar pacote quebrado.
- **Verificação:** ZIP com 1485 arquivos / 13,86 MB / 7 DLLs; extraído em pasta limpa e executado por 6 s: 7/7 DLLs carregadas, nenhuma ausente, nenhuma DLL de codec carregada, janela `Heroes Lore 2: Knight of Frozen Sea (Native Recomp)`, log sem erros/avisos, `assets/rms` criado automaticamente no 1º uso. Teste via ctypes (`SDL_AUDIODRIVER=dummy`): `Mix_OpenAudio` OK, 29/29 sons do jogo carregam (11 WAV com `Mix_LoadWAV`, 18 MIDI com `Mix_LoadMUS`).
- **Arquivos:** `tools/package_windows.py` (novo), `dist_windows/` (staging, ignorado pelo git), `heroes_lore_2_windows_x64.zip` (gerado). `build/` e `CMakeLists.txt` permanecem inalterados (o build de dev continua usando o SDL2_mixer do sistema; o script aplica a DLL mínima no pacote).
