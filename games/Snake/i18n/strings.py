# -*- coding: utf-8 -*-
"""
全语言的界面文案表。

这是多语言功能的唯一文案来源：bake_glyphs.py 从这里取出所有用到的字符
来决定要烘焙哪些字形，而 gen_lang_header.py 用它生成 C++ 语言表。

加一条新文案 = 在 KEYS 里加一个键 + 在每个语言里补上该键的值。
"""

# 语言代码顺序即游戏内选择器的顺序，顺序一旦发布就不要再改（会改变
# 存档里记录的语言编号）。
LANGS = [
    ("en", "English",    "ENGLISH"),
    ("zh", "简体中文",    "SIMPLIFIED CHINESE"),
    ("tw", "繁體中文",    "TRADITIONAL CHINESE"),
    ("ja", "日本語",      "JAPANESE"),
    ("ko", "한국어",      "KOREAN"),
    ("ru", "Русский",    "RUSSIAN"),
    ("es", "Español",    "SPANISH"),
    ("pt", "Português",  "PORTUGUESE"),
    ("fr", "Français",   "FRENCH"),
    ("de", "Deutsch",    "GERMAN"),
]

# 每条文案的英文原文（作为键与回退值）。顺序即 KEYS 顺序。
KEYS = [
    "title1", "title2", "tagline",
    "choose_snake", "choose_lang",
    "press_play", "hint_move", "hint_steer",
    "leaderboard", "boosting", "you",
    "you_died", "press_again", "press_menu",
    "length", "kills", "rank", "rank_of", "best_length", "time_sec",
    "killed", "crashed",
    "lang_label",
    # 设置界面
    "settings", "set_back", "set_mouse", "set_sens", "set_turn", "set_music",
    "set_sfx", "set_quality", "set_fullscreen", "set_fps",
    "on", "off", "abs_mode", "rel_mode", "quality_low", "quality_high",
    "set_hint", "loading",
    # 设置界面的分区标题（DICE 那条「一屏不超过 7 个独特物品」靠它落地：
    # 每个区只有 2-3 行，视线里同时出现的条目数就被压下来了）
    "sec_language", "sec_control", "sec_audio", "sec_video",
    # 无障碍分区。命名是硬约束：闪光相关的那两项绝不能叫「癫痫安全模式」，
    # Game Accessibility Guidelines 明确说过这样命名会伤害玩家、还可能招致
    # 法律风险。它们只是「特效强度」。
    "sec_access", "set_shake", "set_camlead", "set_flash", "set_cb", "set_cbshape",
    "cb_off", "cb_deuter", "cb_protan", "cb_tritan",
    # 暂停菜单
    "paused", "pause_resume", "pause_restart", "pause_settings",
    "pause_menu", "pause_quit", "pause_hint",
    "quit_confirm", "quit_yes", "quit_no",
]

SRC = {
"en": {
 "title1":"SNAKE", "title2":"A R E N A", "tagline":"EAT  GROW  SURVIVE",
 "choose_snake":"CHOOSE YOUR SNAKE", "choose_lang":"CHOOSE YOUR LANGUAGE",
 "press_play":"PRESS  ENTER  OR  CLICK  TO  PLAY",
 "hint_move":"MOVE: MOUSE OR A/D     BOOST: SPACE OR LEFT CLICK",
 "hint_steer":"LEFT / RIGHT ARROWS ALSO STEER",
 "leaderboard":"LEADERBOARD", "boosting":"BOOSTING", "you":"YOU",
 "you_died":"YOU DIED", "press_again":"PRESS  ENTER  TO  PLAY  AGAIN",
 "press_menu":"PRESS  ESC  FOR  THE  MENU",
 "length":"LENGTH", "kills":"KILLS", "rank":"RANK", "rank_of":"RANK %d OF %d",
 "best_length":"BEST LENGTH", "time_sec":"TIME %d SEC",
 "killed":"%s  KILLED  %s", "crashed":"%s  CRASHED",
 "lang_label":"LANGUAGE",
 "settings":"SETTINGS", "set_back":"BACK",
 "set_mouse":"MOUSE", "set_sens":"MOUSE SENSITIVITY", "set_turn":"TURN SPEED",
 "set_music":"MUSIC VOLUME", "set_sfx":"SOUND EFFECTS",
 "set_quality":"GRAPHICS", "set_fullscreen":"FULLSCREEN", "set_fps":"SHOW FPS",
 "on":"ON", "off":"OFF",
 "abs_mode":"POINT AT CURSOR", "rel_mode":"DRAG TO STEER",
 "quality_low":"FAST 720P", "quality_high":"SHARP 1440P",
 "set_hint":"ARROWS SELECT     LEFT / RIGHT ADJUST     ESC BACK",
 "sec_language":"LANGUAGE", "sec_control":"CONTROL",
 "sec_audio":"AUDIO", "sec_video":"DISPLAY",
 "sec_access":"ACCESSIBILITY",
 "set_shake":"SCREEN SHAKE", "set_camlead":"CAMERA LOOK-AHEAD",
 "set_flash":"EFFECTS INTENSITY", "set_cb":"COLOUR VISION",
 "set_cbshape":"SHAPE MARKERS",
 "cb_off":"OFF", "cb_deuter":"DEUTERANOPIA", "cb_protan":"PROTANOPIA",
 "cb_tritan":"TRITANOPIA",
 "loading":"RESIZING BUFFERS...",
 "paused":"PAUSED", "pause_resume":"RESUME", "pause_restart":"RESTART",
 "pause_settings":"SETTINGS", "pause_menu":"MAIN MENU", "pause_quit":"QUIT GAME",
 "pause_hint":"ARROWS SELECT     ENTER CONFIRM     ESC RESUME",
 "quit_confirm":"QUIT TO DESKTOP?  YOUR SETTINGS ARE ALREADY SAVED.",
 "quit_yes":"YES, QUIT", "quit_no":"KEEP PLAYING",
},
"zh": {
 "title1":"贪吃蛇", "title2":"竞技场", "tagline":"吃 大 活 下来",
 "choose_snake":"选择你的蛇", "choose_lang":"选择语言",
 "press_play":"按 回车 或 点击 开始游戏",
 "hint_move":"移动：鼠标 或 A/D     加速：空格 或 左键",
 "hint_steer":"左右方向键 也可以转向",
 "leaderboard":"排行榜", "boosting":"加速中", "you":"你",
 "you_died":"你死了", "press_again":"按 回车 再玩一局",
 "press_menu":"按 ESC 返回菜单",
 "length":"长度", "kills":"击杀", "rank":"排名", "rank_of":"排名 %d / %d",
 "best_length":"最长纪录", "time_sec":"用时 %d 秒",
 "killed":"%s 击杀 %s", "crashed":"%s 撞死了",
 "lang_label":"语言",
 "settings":"设置", "set_back":"返回",
 "set_mouse":"鼠标模式", "set_sens":"鼠标灵敏度", "set_turn":"转向速度",
 "set_music":"音乐音量", "set_sfx":"音效音量",
 "set_quality":"画质", "set_fullscreen":"全屏", "set_fps":"显示帧率",
 "on":"开", "off":"关",
 "abs_mode":"指向鼠标", "rel_mode":"拖动转向",
 "quality_low":"流畅 720P", "quality_high":"精细 1440P",
 "set_hint":"上下选择     左右调整     按 ESC 返回",
 "sec_language":"语言", "sec_control":"操作",
 "sec_audio":"音频", "sec_video":"画面",
 "sec_access":"无障碍",
 "set_shake":"屏幕震动", "set_camlead":"镜头前瞻",
 "set_flash":"特效强度", "set_cb":"色觉辅助",
 "set_cbshape":"形状标记",
 "cb_off":"关闭", "cb_deuter":"绿色盲", "cb_protan":"红色盲",
 "cb_tritan":"蓝黄色盲",
 "loading":"正在调整缓冲…",
 "paused":"暂停", "pause_resume":"继续游戏", "pause_restart":"重新开始",
 "pause_settings":"设置", "pause_menu":"返回主菜单", "pause_quit":"退出游戏",
 "pause_hint":"上下选择     回车确认     ESC 继续",
 "quit_confirm":"退出到桌面？设置已自动保存。",
 "quit_yes":"确定退出", "quit_no":"继续玩",
},
"tw": {
 "title1":"貪吃蛇", "title2":"競技場", "tagline":"吃 大 活 下來",
 "choose_snake":"選擇你的蛇", "choose_lang":"選擇語言",
 "press_play":"按  Enter 或 點擊 開始遊戲",
 "hint_move":"移動：滑鼠 或 A/D     加速：空白鍵 或 左鍵",
 "hint_steer":"左右方向鍵 也可以轉向",
 "leaderboard":"排行榜", "boosting":"加速中", "you":"你",
 "you_died":"你死了", "press_again":"按 Enter 再玩一局",
 "press_menu":"按 ESC 返回選單",
 "length":"長度", "kills":"擊殺", "rank":"排名", "rank_of":"排名 %d / %d",
 "best_length":"最長紀錄", "time_sec":"用時 %d 秒",
 "killed":"%s 擊殺 %s", "crashed":"%s 撞死了",
 "lang_label":"語言",
 "settings":"設定", "set_back":"返回",
 "set_mouse":"滑鼠模式", "set_sens":"滑鼠靈敏度", "set_turn":"轉向速度",
 "set_music":"音樂音量", "set_sfx":"音效音量",
 "set_quality":"畫質", "set_fullscreen":"全螢幕", "set_fps":"顯示幀率",
 "on":"開", "off":"關",
 "abs_mode":"指向滑鼠", "rel_mode":"拖曳轉向",
 "quality_low":"流暢 720P", "quality_high":"精細 1440P",
 "set_hint":"上下選擇     左右調整     按 ESC 返回",
 "sec_language":"語言", "sec_control":"操作",
 "sec_audio":"音訊", "sec_video":"畫面",
 "sec_access":"無障礙",
 "set_shake":"螢幕震動", "set_camlead":"鏡頭前瞻",
 "set_flash":"特效強度", "set_cb":"色覺輔助",
 "set_cbshape":"形狀標記",
 "cb_off":"關閉", "cb_deuter":"綠色盲", "cb_protan":"紅色盲",
 "cb_tritan":"藍黃色盲",
 "loading":"正在調整緩衝…",
 "paused":"暫停", "pause_resume":"繼續遊戲", "pause_restart":"重新開始",
 "pause_settings":"設定", "pause_menu":"返回主選單", "pause_quit":"退出遊戲",
 "pause_hint":"上下選擇     回車確認     ESC 繼續",
 "quit_confirm":"退出到桌面？設定已自動儲存。",
 "quit_yes":"確定退出", "quit_no":"繼續玩",
},
"ja": {
 "title1":"スネーク", "title2":"アリーナ", "tagline":"食べて 伸びて 生き残れ",
 "choose_snake":"スネークを選ぶ", "choose_lang":"言語を選ぶ",
 "press_play":"Enter か クリックで スタート",
 "hint_move":"移動：マウス または A/D   加速：スペース または 左クリック",
 "hint_steer":"左右キーでも 曲がれる",
 "leaderboard":"ランキング", "boosting":"加速中", "you":"あなた",
 "you_died":"やられた", "press_again":"Enter でもう一度",
 "press_menu":"ESC でメニューへ",
 "length":"長さ", "kills":"撃破", "rank":"順位", "rank_of":"順位 %d / %d",
 "best_length":"最長記録", "time_sec":"時間 %d 秒",
 "killed":"%s が %s を撃破", "crashed":"%s が衝突",
 "lang_label":"言語",
 "settings":"設定", "set_back":"戻る",
 "set_mouse":"マウス操作", "set_sens":"マウス感度", "set_turn":"旋回速度",
 "set_music":"音楽音量", "set_sfx":"効果音",
 "set_quality":"画質", "set_fullscreen":"全画面", "set_fps":"FPS 表示",
 "on":"オン", "off":"オフ",
 "abs_mode":"カーソルを指す", "rel_mode":"ドラッグで旋回",
 "quality_low":"軽量 720P", "quality_high":"高精細 1440P",
 "set_hint":"上下で選択   左右で調整   ESC で戻る",
 "sec_language":"言語", "sec_control":"操作",
 "sec_audio":"サウンド", "sec_video":"画面",
 "sec_access":"アクセシビリティ",
 "set_shake":"画面の揺れ", "set_camlead":"カメラ先読み",
 "set_flash":"エフェクト強度", "set_cb":"色覚サポート",
 "set_cbshape":"形状マーカー",
 "cb_off":"オフ", "cb_deuter":"緑色覚異常", "cb_protan":"赤色覚異常",
 "cb_tritan":"青黄色覚異常",
 "loading":"バッファを変更中…",
 "paused":"一時停止", "pause_resume":"再開", "pause_restart":"やり直す",
 "pause_settings":"設定", "pause_menu":"メインメニュー", "pause_quit":"ゲームを終了",
 "pause_hint":"上下で選択   Enterで決定   ESCで再開",
 "quit_confirm":"デスクトップに戻りますか？設定は保存済みです。",
 "quit_yes":"はい、終了", "quit_no":"続ける",
},
"ko": {
 "title1":"뱀", "title2":"아레나", "tagline":"먹고  자라고  살아남아라",
 "choose_snake":"뱀을 고르세요", "choose_lang":"언어 선택",
 "press_play":"Enter 또는 클릭으로 시작",
 "hint_move":"이동：마우스 또는 A/D   가속：스페이스 또는 좌클릭",
 "hint_steer":"좌우 방향키로도 조종",
 "leaderboard":"순위표", "boosting":"가속 중", "you":"나",
 "you_died":"죽었습니다", "press_again":"Enter 로 다시 시작",
 "press_menu":"ESC 로 메뉴로",
 "length":"길이", "kills":"킬", "rank":"순위", "rank_of":"순위 %d / %d",
 "best_length":"최고 기록", "time_sec":"시간 %d 초",
 "killed":"%s 가 %s 를 처치", "crashed":"%s 충돌",
 "lang_label":"언어",
 "settings":"설정", "set_back":"뒤로",
 "set_mouse":"마우스 방식", "set_sens":"마우스 감도", "set_turn":"회전 속도",
 "set_music":"음악 볼륨", "set_sfx":"효과음",
 "set_quality":"화질", "set_fullscreen":"전체 화면", "set_fps":"FPS 표시",
 "on":"켜기", "off":"끄기",
 "abs_mode":"커서 가리키기", "rel_mode":"드래그로 조종",
 "quality_low":"빠름 720P", "quality_high":"선명 1440P",
 "set_hint":"위아래 선택   좌우 조절   ESC 뒤로",
 "sec_language":"언어", "sec_control":"조작",
 "sec_audio":"사운드", "sec_video":"화면",
 "sec_access":"접근성",
 "set_shake":"화면 흔들림", "set_camlead":"카메라 선행",
 "set_flash":"효과 강도", "set_cb":"색각 지원",
 "set_cbshape":"모양 표시",
 "cb_off":"끔", "cb_deuter":"녹색약", "cb_protan":"적색약",
 "cb_tritan":"청황색약",
 "loading":"버퍼 조정 중…",
 "paused":"일시정지", "pause_resume":"계속하기", "pause_restart":"다시 시작",
 "pause_settings":"설정", "pause_menu":"메인 메뉴", "pause_quit":"게임 종료",
 "pause_hint":"위아래 선택   Enter 확인   ESC 계속",
 "quit_confirm":"바탕 화면으로 나갈까요? 설정은 저장되었습니다.",
 "quit_yes":"예, 종료", "quit_no":"계속하기",
},
"ru": {
 "title1":"ЗМЕЙКА", "title2":"АРЕНА", "tagline":"ЕШЬ  РАСТИ  ВЫЖИВАЙ",
 "choose_snake":"ВЫБЕРИТЕ ЗМЕЙКУ", "choose_lang":"ВЫБОР ЯЗЫКА",
 "press_play":"НАЖМИТЕ  ENTER  ИЛИ  КЛИКНИТЕ",
 "hint_move":"ДВИЖЕНИЕ: МЫШЬ ИЛИ A/D   УСКОРЕНИЕ: ПРОБЕЛ ИЛИ ЛКМ",
 "hint_steer":"СТРЕЛКИ ВЛЕВО / ВПРАВО ТОЖЕ ПОВОРАЧИВАЮТ",
 "leaderboard":"ТАБЛИЦА", "boosting":"УСКОРЕНИЕ", "you":"ВЫ",
 "you_died":"ВЫ ПОГИБЛИ", "press_again":"ENTER  —  ИГРАТЬ  СНОВА",
 "press_menu":"ESC  —  В  МЕНЮ",
 "length":"ДЛИНА", "kills":"УБИЙСТВА", "rank":"МЕСТО", "rank_of":"МЕСТО %d ИЗ %d",
 "best_length":"РЕКОРД", "time_sec":"ВРЕМЯ %d СЕК",
 "killed":"%s  УБИЛ  %s", "crashed":"%s  РАЗБИЛСЯ",
 "lang_label":"ЯЗЫК",
 "settings":"НАСТРОЙКИ", "set_back":"НАЗАД",
 "set_mouse":"МЫШЬ", "set_sens":"ЧУВСТВИТЕЛЬНОСТЬ", "set_turn":"СКОРОСТЬ ПОВОРОТА",
 "set_music":"ГРОМКОСТЬ МУЗЫКИ", "set_sfx":"ЗВУКОВЫЕ ЭФФЕКТЫ",
 "set_quality":"ГРАФИКА", "set_fullscreen":"ПОЛНЫЙ ЭКРАН", "set_fps":"ПОКАЗ FPS",
 "on":"ВКЛ", "off":"ВЫКЛ",
 "abs_mode":"НА КУРСОР", "rel_mode":"ТЯНУТЬ МЫШЬЮ",
 "quality_low":"БЫСТРО 720P", "quality_high":"ЧЁТКО 1440P",
 "set_hint":"СТРЕЛКИ ВЫБОР   ВЛЕВО / ВПРАВО ИЗМЕНИТЬ   ESC НАЗАД",
 "sec_language":"ЯЗЫК", "sec_control":"УПРАВЛЕНИЕ",
 "sec_audio":"ЗВУК", "sec_video":"ЭКРАН",
 "sec_access":"ДОСТУПНОСТЬ",
 "set_shake":"ТРЯСКА ЭКРАНА", "set_camlead":"ОПЕРЕЖЕНИЕ КАМЕРЫ",
 "set_flash":"СИЛА ЭФФЕКТОВ", "set_cb":"ЦВЕТОВОСПРИЯТИЕ",
 "set_cbshape":"МЕТКИ ФОРМЫ",
 "cb_off":"ВЫКЛ", "cb_deuter":"ДЕЙТЕРАНОПИЯ", "cb_protan":"ПРОТАНОПИЯ",
 "cb_tritan":"ТРИТАНОПИЯ",
 "loading":"ПЕРЕСТРОЙКА БУФЕРОВ…",
 "paused":"ПАУЗА", "pause_resume":"ПРОДОЛЖИТЬ", "pause_restart":"ЗАНОВО",
 "pause_settings":"НАСТРОЙКИ", "pause_menu":"ГЛАВНОЕ МЕНЮ", "pause_quit":"ВЫЙТИ ИЗ ИГРЫ",
 "pause_hint":"СТРЕЛКИ ВЫБОР   ENTER ПОДТВЕРДИТЬ   ESC ПРОДОЛЖИТЬ",
 "quit_confirm":"ВЫЙТИ НА РАБОЧИЙ СТОЛ? НАСТРОЙКИ УЖЕ СОХРАНЕНЫ.",
 "quit_yes":"ДА, ВЫЙТИ", "quit_no":"ПРОДОЛЖИТЬ",
},
"es": {
 "title1":"SERPIENTE", "title2":"ARENA", "tagline":"COME  CRECE  SOBREVIVE",
 "choose_snake":"ELIGE TU SERPIENTE", "choose_lang":"ELIGE TU IDIOMA",
 "press_play":"PULSA  ENTER  O  HAZ  CLIC",
 "hint_move":"MOVER: RATÓN O A/D    TURBO: ESPACIO O CLIC IZQ",
 "hint_steer":"FLECHAS IZQ / DER TAMBIÉN GIRAN",
 "leaderboard":"CLASIFICACIÓN", "boosting":"TURBO", "you":"TÚ",
 "you_died":"HAS MUERTO", "press_again":"PULSA  ENTER  PARA  REPETIR",
 "press_menu":"PULSA  ESC  PARA  EL  MENÚ",
 "length":"LARGO", "kills":"BAJAS", "rank":"PUESTO", "rank_of":"PUESTO %d DE %d",
 "best_length":"RÉCORD", "time_sec":"TIEMPO %d SEG",
 "killed":"%s  MATÓ  A  %s", "crashed":"%s  CHOCÓ",
 "lang_label":"IDIOMA",
 "settings":"AJUSTES", "set_back":"VOLVER",
 "set_mouse":"RATÓN", "set_sens":"SENSIBILIDAD", "set_turn":"VELOCIDAD DE GIRO",
 "set_music":"VOLUMEN DE MÚSICA", "set_sfx":"EFECTOS DE SONIDO",
 "set_quality":"GRÁFICOS", "set_fullscreen":"PANTALLA COMPLETA", "set_fps":"MOSTRAR FPS",
 "on":"SÍ", "off":"NO",
 "abs_mode":"APUNTAR AL CURSOR", "rel_mode":"ARRASTRAR PARA GIRAR",
 "quality_low":"RÁPIDO 720P", "quality_high":"NÍTIDO 1440P",
 "set_hint":"FLECHAS ELEGIR   IZQ / DER AJUSTAR   ESC VOLVER",
 "sec_language":"IDIOMA", "sec_control":"CONTROLES",
 "sec_audio":"AUDIO", "sec_video":"PANTALLA",
 "sec_access":"ACCESIBILIDAD",
 "set_shake":"VIBRACIÓN", "set_camlead":"AVANCE DE CÁMARA",
 "set_flash":"INTENSIDAD DE EFECTOS", "set_cb":"VISIÓN DEL COLOR",
 "set_cbshape":"MARCAS DE FORMA",
 "cb_off":"NO", "cb_deuter":"DEUTERANOPIA", "cb_protan":"PROTANOPIA",
 "cb_tritan":"TRITANOPIA",
 "loading":"AJUSTANDO BÚFERES…",
 "paused":"PAUSA", "pause_resume":"CONTINUAR", "pause_restart":"REINICIAR",
 "pause_settings":"AJUSTES", "pause_menu":"MENÚ PRINCIPAL", "pause_quit":"SALIR DEL JUEGO",
 "pause_hint":"FLECHAS ELEGIR   ENTER CONFIRMAR   ESC CONTINUAR",
 "quit_confirm":"¿SALIR AL ESCRITORIO? LOS AJUSTES YA ESTÁN GUARDADOS.",
 "quit_yes":"SÍ, SALIR", "quit_no":"SEGUIR JUGANDO",
},
"pt": {
 "title1":"COBRA", "title2":"ARENA", "tagline":"COMER  CRESCER  SOBREVIVER",
 "choose_snake":"ESCOLHA SUA COBRA", "choose_lang":"ESCOLHA O IDIOMA",
 "press_play":"PRESSIONE  ENTER  OU  CLIQUE",
 "hint_move":"MOVER: MOUSE OU A/D    TURBO: ESPAÇO OU CLIQUE",
 "hint_steer":"SETAS ESQ / DIR TAMBÉM VIRAM",
 "leaderboard":"CLASSIFICAÇÃO", "boosting":"TURBO", "you":"VOCÊ",
 "you_died":"VOCÊ MORREU", "press_again":"ENTER  PARA  JOGAR  DE  NOVO",
 "press_menu":"ESC  PARA  O  MENU",
 "length":"TAMANHO", "kills":"ABATES", "rank":"POSIÇÃO", "rank_of":"POSIÇÃO %d DE %d",
 "best_length":"RECORDE", "time_sec":"TEMPO %d SEG",
 "killed":"%s  MATOU  %s", "crashed":"%s  BATEU",
 "lang_label":"IDIOMA",
 "settings":"AJUSTES", "set_back":"VOLTAR",
 "set_mouse":"MOUSE", "set_sens":"SENSIBILIDADE", "set_turn":"VELOCIDADE DE CURVA",
 "set_music":"VOLUME DA MÚSICA", "set_sfx":"EFEITOS SONOROS",
 "set_quality":"GRÁFICOS", "set_fullscreen":"TELA CHEIA", "set_fps":"MOSTRAR FPS",
 "on":"LIG", "off":"DESL",
 "abs_mode":"APONTAR PARA O CURSOR", "rel_mode":"ARRASTAR PARA CURVAR",
 "quality_low":"RÁPIDO 720P", "quality_high":"NÍTIDO 1440P",
 "set_hint":"SETAS ESCOLHER   ESQ / DIR AJUSTAR   ESC VOLTAR",
 "sec_language":"IDIOMA", "sec_control":"CONTROLES",
 "sec_audio":"ÁUDIO", "sec_video":"TELA",
 "sec_access":"ACESSIBILIDADE",
 "set_shake":"TREMOR DE TELA", "set_camlead":"ANTECIPAÇÃO DA CÂMERA",
 "set_flash":"INTENSIDADE DOS EFEITOS", "set_cb":"VISÃO DE CORES",
 "set_cbshape":"MARCADORES DE FORMA",
 "cb_off":"NÃO", "cb_deuter":"DEUTERANOPIA", "cb_protan":"PROTANOPIA",
 "cb_tritan":"TRITANOPIA",
 "loading":"AJUSTANDO BUFFERS…",
 "paused":"PAUSA", "pause_resume":"CONTINUAR", "pause_restart":"REINICIAR",
 "pause_settings":"OPÇÕES", "pause_menu":"MENU PRINCIPAL", "pause_quit":"SAIR DO JOGO",
 "pause_hint":"SETAS ESCOLHER   ENTER CONFIRMAR   ESC CONTINUAR",
 "quit_confirm":"SAIR PARA A ÁREA DE TRABALHO? AS OPÇÕES JÁ ESTÃO SALVAS.",
 "quit_yes":"SIM, SAIR", "quit_no":"CONTINUAR",
},
"fr": {
 "title1":"SERPENT", "title2":"ARÈNE", "tagline":"MANGE  GRANDIS  SURVIS",
 "choose_snake":"CHOISISSEZ VOTRE SERPENT", "choose_lang":"CHOISISSEZ LA LANGUE",
 "press_play":"APPUYEZ  SUR  ENTRÉE  OU  CLIQUEZ",
 "hint_move":"BOUGER: SOURIS OU A/D    TURBO: ESPACE OU CLIC GAUCHE",
 "hint_steer":"FLÈCHES GAUCHE / DROITE AUSSI",
 "leaderboard":"CLASSEMENT", "boosting":"TURBO", "you":"VOUS",
 "you_died":"VOUS ÊTES MORT", "press_again":"ENTRÉE  POUR  REJOUER",
 "press_menu":"ÉCHAP  POUR  LE  MENU",
 "length":"LONGUEUR", "kills":"ÉLIMINATIONS", "rank":"RANG", "rank_of":"RANG %d SUR %d",
 "best_length":"RECORD", "time_sec":"TEMPS %d SEC",
 "killed":"%s  A  TUÉ  %s", "crashed":"%s  A  PERCUTÉ",
 "lang_label":"LANGUE",
 "settings":"RÉGLAGES", "set_back":"RETOUR",
 "set_mouse":"SOURIS", "set_sens":"SENSIBILITÉ", "set_turn":"VITESSE DE VIRAGE",
 "set_music":"VOLUME MUSIQUE", "set_sfx":"EFFETS SONORES",
 "set_quality":"GRAPHISMES", "set_fullscreen":"PLEIN ÉCRAN", "set_fps":"AFFICHER FPS",
 "on":"OUI", "off":"NON",
 "abs_mode":"VISER LE CURSEUR", "rel_mode":"GLISSER POUR TOURNER",
 "quality_low":"RAPIDE 720P", "quality_high":"NET 1440P",
 "set_hint":"FLÈCHES CHOISIR   GAUCHE / DROITE RÉGLER   ÉCHAP RETOUR",
 "sec_language":"LANGUE", "sec_control":"CONTRÔLES",
 "sec_audio":"AUDIO", "sec_video":"AFFICHAGE",
 "sec_access":"ACCESSIBILITÉ",
 "set_shake":"TREMBLEMENT", "set_camlead":"ANTICIPATION CAMÉRA",
 "set_flash":"INTENSITÉ DES EFFETS", "set_cb":"VISION DES COULEURS",
 "set_cbshape":"MARQUEURS DE FORME",
 "cb_off":"NON", "cb_deuter":"DEUTÉRANOPIE", "cb_protan":"PROTANOPIE",
 "cb_tritan":"TRITANOPIE",
 "loading":"AJUSTEMENT DES TAMPONS…",
 "paused":"PAUSE", "pause_resume":"REPRENDRE", "pause_restart":"RECOMMENCER",
 "pause_settings":"RÉGLAGES", "pause_menu":"MENU PRINCIPAL", "pause_quit":"QUITTER LE JEU",
 "pause_hint":"FLÈCHES CHOISIR   ENTRÉE CONFIRMER   ÉCHAP REPRENDRE",
 "quit_confirm":"QUITTER VERS LE BUREAU ? LES RÉGLAGES SONT DÉJÀ ENREGISTRÉS.",
 "quit_yes":"OUI, QUITTER", "quit_no":"CONTINUER",
},
"de": {
 "title1":"SCHLANGE", "title2":"ARENA", "tagline":"FRISS  WACHSE  ÜBERLEBE",
 "choose_snake":"WÄHLE DEINE SCHLANGE", "choose_lang":"SPRACHE WÄHLEN",
 "press_play":"ENTER  ODER  KLICKEN  ZUM  SPIELEN",
 "hint_move":"BEWEGEN: MAUS ODER A/D    BOOST: LEERTASTE ODER KLICK",
 "hint_steer":"PFEILTATEN LINKS / RECHTS LENKEN AUCH",
 "leaderboard":"RANGLISTE", "boosting":"BOOST", "you":"DU",
 "you_died":"DU BIST TOT", "press_again":"ENTER  FÜR  NOCHMAL",
 "press_menu":"ESC  FÜR  DAS  MENÜ",
 "length":"LÄNGE", "kills":"KILLS", "rank":"PLATZ", "rank_of":"PLATZ %d VON %d",
 "best_length":"REKORD", "time_sec":"ZEIT %d SEK",
 "killed":"%s  TÖTETE  %s", "crashed":"%s  KRACHTE",
 "lang_label":"SPRACHE",
 "settings":"EINSTELLUNGEN", "set_back":"ZURÜCK",
 "set_mouse":"MAUS", "set_sens":"MAUSEMPFINDLICHKEIT", "set_turn":"DREHGESCHWINDIGKEIT",
 "set_music":"MUSIKLAUTSTÄRKE", "set_sfx":"SOUNDEFFEKTE",
 "set_quality":"GRAFIK", "set_fullscreen":"VOLLBILD", "set_fps":"FPS ANZEIGEN",
 "on":"EIN", "off":"AUS",
 "abs_mode":"AUF CURSOR ZIELEN", "rel_mode":"ZIEHEN ZUM LENKEN",
 "quality_low":"SCHNELL 720P", "quality_high":"SCHARF 1440P",
 "set_hint":"PFEILE WÄHLEN   LINKS / RECHTS ÄNDERN   ESC ZURÜCK",
 "sec_language":"SPRACHE", "sec_control":"STEUERUNG",
 "sec_audio":"TON", "sec_video":"BILD",
 "sec_access":"BARRIEREFREIHEIT",
 "set_shake":"BILDSCHIRMWACKELN", "set_camlead":"KAMERAVORLAUF",
 "set_flash":"EFFEKTSTÄRKE", "set_cb":"FARBSEHEN",
 "set_cbshape":"FORMMARKER",
 "cb_off":"AUS", "cb_deuter":"DEUTERANOPIE", "cb_protan":"PROTANOPIE",
 "cb_tritan":"TRITANOPIE",
 "loading":"PUFFER WIRD ANGEPASST…",
 "paused":"PAUSE", "pause_resume":"FORTSETZEN", "pause_restart":"NEU STARTEN",
 "pause_settings":"EINSTELLUNGEN", "pause_menu":"HAUPTMENÜ", "pause_quit":"SPIEL BEENDEN",
 "pause_hint":"PFEILE WÄHLEN   ENTER BESTÄTIGEN   ESC FORTSETZEN",
 "quit_confirm":"ZUM DESKTOP ZURÜCK? EINSTELLUNGEN SIND BEREITS GESPEICHERT.",
 "quit_yes":"JA, BEENDEN", "quit_no":"WEITERSPIELEN",
},
}


def all_chars():
    """所有语言里出现过的、非 ASCII 的字符（用于决定烘焙哪些字形）。

    注意必须把 LANGS 里的 native 名字也算进来：语言选择器直接用 native
    画每一行的名字，而 native 只出现在 LANGS 中、不在 SRC 表里。早先漏掉
    这一步，导致「简体中文」只有「中」有字形、其余三字全空白。
    """
    chars = set()
    for code, native, en in LANGS:
        # 语言自身的名字与英文名都可能在界面上出现
        for name in (native, en):
            for ch in name:
                if ord(ch) > 127:
                    chars.add(ch)
        table = SRC[code]
        for k in KEYS:
            for ch in table[k]:
                if ord(ch) > 127:
                    chars.add(ch)
    return chars


def _baked_codepoints():
    """读已生成的 src/part01b_glyphs.h，返回其中烘焙好的码位集合。

    找不到文件时返回 None（例如首次生成字形之前）。
    """
    import io, os, re
    here = os.path.dirname(os.path.abspath(__file__))
    path = os.path.join(os.path.dirname(here), "src", "part01b_glyphs.h")
    if not os.path.exists(path):
        return None
    text = io.open(path, encoding="utf-8").read()
    return set(int(m, 16) for m in re.findall(r"0x([0-9A-Fa-f]{4,6})u", text))


if __name__ == "__main__":
    import sys
    # 自检：每个语言都必须把 KEYS 补全，且格式串的 %d/%s 个数要一致
    bad = 0
    for code, native, en in LANGS:
        t = SRC.get(code)
        if t is None:
            print("MISSING LANG", code); bad += 1; continue
        for k in KEYS:
            if k not in t:
                print("MISSING KEY", code, k); bad += 1
        for k in t:
            if k not in KEYS:
                print("EXTRA KEY", code, k); bad += 1
        for k in KEYS:
            if k in t:
                a, b = SRC["en"][k].count("%"), t[k].count("%")
                if a != b:
                    print("PLACEHOLDER MISMATCH", code, k, a, b); bad += 1
    for code, native, en in LANGS:
        if not native or not en:
            print("EMPTY NAME", code); bad += 1

    # 自检：界面上会画的每一个非 ASCII 字符都必须有字形。
    # 这条断言是为了防止再出现「语言名只有部分字有字形」那类静默缺字。
    chars = all_chars()
    print("chars to bake:", len(chars))

    baked = _baked_codepoints()
    if baked is None:
        print("note: src/part01b_glyphs.h not found, skipped coverage check")
    else:
        missing = sorted(c for c in chars if ord(c) not in baked)
        if missing:
            print("MISSING GLYPHS (%d): %s" % (len(missing), "".join(missing)))
            bad += 1
        else:
            print("glyph coverage: all %d chars present" % len(chars))

    print("OK" if bad == 0 else "FAILED (%d)" % bad)
    sys.exit(1 if bad else 0)
