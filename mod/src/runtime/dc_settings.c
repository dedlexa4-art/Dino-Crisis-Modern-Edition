/* dc_settings — навигация, файл настроек и отрисовка меню. См. dc_settings.h. */
#include "dc_settings.h"
#include "dc_font.h"
#include "dc_binds.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include <SDL.h>

/* 10.10.2026: строка назначения DC_OPT_BIND: lo - действие DCB_*, hi - устройство; тип игры, чью раскладку правят, -
 * строка «Для типа игры» вверху подстраницы (dcb_edit_mode: при входе - текущий тип, переключается там же) */
#define BIND_DEV(o)  (((int)((o)->hi + 0.5f)) & 1)
#define BIND_MODE(o) ((void)(o), dcb_edit_mode())
/* ⭐ 01.11.2026 (сверка Controls, игрок: «Tank ... делаем»): main.cpp - танковое ли движение у типа игры (подписи Turn Left /
 * Turn Right); DC_ROW_TITLE помечает подписи строк, которые меню подставляет на ходу, - menu_strings.py берёт их в атлас */
int dc_bind_turn_titles(int orig);
#define DC_ROW_TITLE(s) (s)

static const DcOpt  *s_opts;
static int           s_count;
static const char  **s_pages;
static int           s_page_count;

/* ---- ЯЗЫК МЕНЮ (2026-09-01) --------------------------------------------
 * Игрок: «почему меню настроек сейчас на русском, всё остальное же на
 * английском». Основной язык теперь английский — таблица опций в main.cpp
 * объявлена по-английски, а русский получается переводом здесь. Так добавить
 * третий язык — это дописать колонку, а не переписывать таблицу.
 * Со временем сюда же придёт язык озвучки; пока только текст. */
int g_dc_menu_lang = 0;   /* ui.lang: 0 English (по умолчанию) ... 9 арабский (en ru de es fr pt ja zh it ar) */

static const char *const s_tr[][2] = {
    /* вкладки */
    { "SCREEN", "ЭКРАН" }, { "CAMERA", "КАМЕРА" },
    { "CONTROLS", "УПРАВЛЕНИЕ" }, { "INTERFACE", "ИНТЕРФЕЙС" },
    /* опции */
    { "Language", "Язык" },
    /* подсказка пропуска катсцены */
    { "Skip", "Пропустить" },
    { "Skipping...", "Пропускаем..." },
    { "Skipped", "Пропущено" },
    { "SPACE", "ПРОБЕЛ" },
    { "Cutscene Skip", "Пропуск катсцен" },
    { "Any button shows the prompt; hold Start or Space for 2 s to skip a scene or movie",
      "Любая кнопка показывает подсказку; удержание Start или Пробела 2 с пропускает сцену или ролик" },
    { "Menu and interface language", "Язык меню и интерфейса" },
    /* экран «Раскладка управления» (dc_splash.cpp) */
    { "Controls Layout", "Раскладка управления" },
    { "Gamepad and keyboard buttons on one screen", "Кнопки геймпада и клавиатуры на одном экране" },
    { "Display Mode", "Режим отображения" },
    { "Windowed, borderless or fullscreen", "Окно, без рамки или во весь экран" },
    { "Resolution", "Разрешение экрана" },
    { "Window changes at once, render size on next launch",
      "Окно меняется сразу, разрешение картинки - со следующего запуска" },
    { "V-Sync", "Вертикальная синхронизация" },
    { "Locks the frame to the monitor, removing tearing",
      "Убирает разрывы картинки, привязывая кадр к монитору" },
    { "FPS Limit", "Ограничение FPS" },
    { "Upper bound on the frame rate", "Верхний предел частоты кадров" },
    { "Brightness", "Яркость" },
    { "Makes the whole picture lighter or darker", "Светлее или темнее общая картинка" },
    { "Camera Sensitivity", "Чувствительность камеры" },
    { "Look speed during normal movement", "Скорость обзора при обычном движении" },
    { "Aim Sensitivity", "Чувствительность при прицеливании" },
    { "Separate speed while the weapon is raised", "Отдельная скорость, когда оружие поднято" },
    { "Invert Horizontal", "Инверсия по горизонтали" },
    { "Look turns the opposite way", "Обзор поворачивается в обратную сторону" },
    { "Invert Vertical", "Инверсия по вертикали" },
    { "Same for looking up and down", "То же для наклона вверх-вниз" },
    { "Camera Distance", "Дальность камеры" },
    { "How far the camera sits behind Regina", "Насколько далеко камера стоит за Региной" },
    { "Control Type", "Тип управления" },
    { "Modern walks where the camera looks; classic is the original tank control",
      "Современное - идём куда смотрит камера; классическое - как в оригинале" },
    { "Swap Mouse Buttons", "Инверсия кнопок мыши" },
    { "Left becomes aim, right becomes fire", "Левая станет прицелом, правая - выстрелом" },
    { "Lock Cursor", "Фиксация курсора" },
    { "Cursor stays inside the window during play", "Курсор не выходит за пределы окна во время игры" },
    { "Stick Dead Zone", "Мёртвая зона" },
    { "How far to push the stick before the view moves (%)",
      "Насколько отклонить стик, чтобы обзор начал двигаться (%)" },
    { "Crosshair", "Прицел" },
    { "Crosshair at the centre while the weapon is raised",
      "Перекрестие в центре экрана, пока оружие поднято" },
    { "Shape of the aim marker at the centre of the screen",
      "Вид отметки прицела в центре экрана" },
    { "Shape of the aim marker: each weapon has its own, or one fixed shape",
      "Вид отметки прицела: своя у каждого оружия или одна на всё" },
    { "Per Weapon", "По оружию" },
    { "Damage Numbers", "Цифры урона" },
    { "Debug: shows the damage of every hit in the corner",
      "Отладка: показывает урон каждого попадания в углу экрана" },
    { "Crosshair On Target", "Прицел на цели" },
    { "Turns red when the shot would hit a creature",
      "Краснеет, когда выстрел попадёт по противнику" },
    { "Focus Aim", "Сведение прицела" },
    { "The crosshair settles while standing still; a wide one hits softer, firing opens it again",
      "Стоя на месте прицел сводится; разведённый бьёт слабее, выстрел разводит его снова" },
    { "Cross", "Перекрестие" }, { "Dot", "Точка" }, { "Red Cross", "Красное перекрестие" },
    { "Crosshair + Damage", "Прицел и урон" },
    /* вкладка GAME — родные страницы OPTION игры как подпункты (2026-09-02) */
    { "WEAPON AIM", "ПРИЦЕЛ ОРУЖИЯ" },
    { "Handgun: Tuning", "Пистолет: доводка" }, { "Handgun: Forward Tilt", "Пистолет: наклон вперёд" }, { "Handgun: Side Turn", "Пистолет: поворот вбок" },
    { "Shotgun: Tuning", "Дробовик: доводка" }, { "Shotgun: Forward Tilt", "Дробовик: наклон вперёд" }, { "Shotgun: Side Turn", "Дробовик: поворот вбок" },
    { "Grenade Gun: Tuning", "Гранатомёт: доводка" }, { "Grenade Gun: Forward Tilt", "Гранатомёт: наклон вперёд" }, { "Grenade Gun: Side Turn", "Гранатомёт: поворот вбок" },
    { "Our aim-pose adjustment for this weapon: raise blend, hand-over smoothing, offsets",
      "Наша доводка позы прицела для этого оружия: морф вскидывания, сглаживание стыка, поправки" },
    { "Turns the arms about the shoulder line: + raises the weapon (degrees)",
      "Поворот рук вокруг линии плеч: + поднимает оружие (градусы)" },
    { "Turns the arms about the vertical: + to the right (degrees)",
      "Поворот рук вокруг вертикали: + вправо (градусы)" },
    { "GAME", "ИГРА" },
    { "Key Config", "Настройка кнопок" },
    { "Button type, auto targeting, vibration: the game's own screen",
      "Тип кнопок, автоприцел, вибрация - экран самой игры" },
    { "Sound", "Звук" },
    { "BGM and SE volume, stereo or mono: the game's own screen",
      "Громкость музыки и эффектов, стерео или моно - экран самой игры" },
    { "Monitor Tuning", "Настройка монитора" },
    { "The game's colour-bar brightness test", "Тест яркости по цветным полосам - экран самой игры" },
    { "Reset", "Сброс" },
    { "Return to the title screen (the game asks to confirm)",
      "Вернуться на титульный экран (игра спросит подтверждение)" },
    { "Available in the game world only", "Доступно только в игре - не в меню и не в роликах" },
    { "Opening the game's screen...", "Открываю экран игры..." },
    /* титульные надписи игры (перерисовываются нашим шрифтом в VRAM, gpu.c);
     * ширина ячеек 80 / 88 / 56 / 128 px — перевод должен влезать */
    { "NEW GAME", "НОВАЯ ИГРА" }, { "LOAD GAME", "ЗАГРУЗИТЬ" },
    { "OPTION", "ОПЦИИ" }, { "PUSH START BUTTON", "НАЖМИТЕ START" },
    /* значения */
    { "Windowed", "Окно" }, { "Borderless", "Без рамки" }, { "Fullscreen", "Полный экран" },
    { "Unlimited", "Без ограничения" },
    { "Modern", "Современная" }, { "Tank", "Танковая" },
    { "English", "English" }, { "Russian", "Русский" },
    { "On", "Вкл" }, { "Off", "Выкл" },
    /* служебные строки */
    { "Applies after a restart", "Применится после перезапуска" },
    { "Press ENTER to apply", "Нажмите ENTER, чтобы применить" },
    { "Could not write dc_user.cfg", "Не удалось записать dc_user.cfg" },
    { "Settings saved", "Настройки сохранены" },
    { "Q/TAB tabs   arrows select   ESC exit", "Q/TAB вкладки   стрелки выбор   ESC выход" },
    { "TAB/Q tabs   arrows/WASD select   ENTER change   ESC back   |   L1/R1   Cross   Circle",
      "TAB/Q вкладки   стрелки/WASD выбор   ENTER изменить   ESC назад   |   L1/R1   Крест   Круг" },
};

/* ---- ВОСЕМЬ ЯЗЫКОВ (10.09.2026) ---------------------------------------------
 * Игрок: «выбираем язык — все наши меню, подписи, опции в моде переключаются
 * на этот язык; по умолчанию английский». Набор и порядок — как у установщика
 * мода. Здесь всё, что игрок видит: вкладки, пункты и подсказки меню, значения,
 * сообщения, строка управления, подсказка пропуска сцены. Колонки — ui.lang.
 * Таблица s_tr выше осталась запасной для русского: в ней ещё строки скрытых
 * страниц (доводка прицела, родное OPTION), которых игрок сейчас не видит.
 * Японский и китайский рисуются системным шрифтом Windows (dc_font.c).
 * 20.10.2026: девятый язык - итальянский, колонка it в конце строки (ui.lang 8).
 * 27.10.2026: десятый - арабский, колонка ar (ui.lang 9); справа налево и со связанными буквами его рисует dc_font.c. */

static const char *const s_tr8[][DC_LANG_COUNT] = {
    /* en, ru, de, es, fr, pt-BR, ja, zh, it, ar */
    { "GAME", "ИГРА", "SPIEL", "JUEGO", "JEU", "JOGO", "ゲーム", "游戏", "GIOCO", "اللعبة" },
    { "SCREEN", "ЭКРАН", "BILDSCHIRM", "PANTALLA", "ÉCRAN", "TELA", "画面", "画面", "SCHERMO", "الشاشة" },
    { "CAMERA", "КАМЕРА", "KAMERA", "CÁMARA", "CAMÉRA", "CÂMERA", "カメラ", "镜头", "TELECAMERA", "الكاميرا" },
    { "CONTROLS", "УПРАВЛЕНИЕ", "STEUERUNG", "CONTROLES", "COMMANDES", "CONTROLES", "操作", "操作", "COMANDI", "التحكم" },
    { "Language", "Язык", "Sprache", "Idioma", "Langue", "Idioma", "言語", "语言", "Lingua", "اللغة" },
    { "Menu and interface language", "Язык меню и интерфейса", "Sprache von Menü und Oberfläche",
      "Idioma del menú y la interfaz", "Langue des menus et de l'interface", "Idioma do menu e da interface",
      "メニューとインターフェースの言語", "菜单和界面语言", "Lingua dei menu e dell'interfaccia", "لغة القوائم والواجهة" },
    { "Display Mode", "Режим отображения", "Anzeigemodus", "Modo de pantalla", "Mode d'affichage",
      "Modo de exibição", "表示モード", "显示模式", "Modalità schermo", "وضع العرض" },
    { "Windowed, borderless or fullscreen. F11 or Alt+Enter: fullscreen on / off",
      "Окно, без рамки или во весь экран. F11 или Alt+Enter - во весь экран и обратно",
      "Fenster, randlos oder Vollbild. F11 oder Alt+Enter: Vollbild an / aus",
      "Ventana, sin bordes o pantalla completa. F11 o Alt+Enter: pantalla completa sí / no",
      "Fenêtré, sans bordure ou plein écran. F11 ou Alt+Entrée : plein écran oui / non",
      "Janela, sem bordas ou tela cheia. F11 ou Alt+Enter: tela cheia sim / não",
      "ウィンドウ、ボーダーレス、フルスクリーン。F11 か Alt+Enter でフルスクリーンの切り替え",
      "窗口、无边框或全屏。F11 或 Alt+Enter：切换全屏",
      "Finestra, senza bordi o schermo intero. F11 o Alt+Invio: schermo intero sì / no",
      "نافذة، أو بلا حواف، أو ملء الشاشة. F11 أو Alt+Enter: تشغيل ملء الشاشة وإيقافه" },
    { "Window Size", "Размер окна", "Fenstergröße", "Tamaño de la ventana", "Taille de la fenêtre",
      "Tamanho da janela", "ウィンドウサイズ", "窗口大小", "Dimensioni finestra", "حجم النافذة" },
    { "Size of the game window in windowed mode", "Размер окна игры в оконном режиме",
      "Größe des Spielfensters im Fenstermodus", "Tamaño de la ventana del juego en modo ventana",
      "Taille de la fenêtre du jeu en mode fenêtré", "Tamanho da janela do jogo no modo janela",
      "ウィンドウモードでのゲームウィンドウの大きさ", "窗口模式下游戏窗口的大小", "Dimensioni della finestra di gioco in modalità finestra",
      "حجم نافذة اللعبة في وضع النافذة" },
    /* 10.10.2026: разрешение рендера (main.cpp scr.render) */
    { "Render Resolution", "Разрешение рендера", "Renderauflösung", "Resolución de renderizado", "Résolution de rendu",
      "Resolução de renderização", "レンダリング解像度", "渲染分辨率", "Risoluzione di rendering", "دقة التصيير" },
    { "Lines in the picture. 240p as on the original console; more is sharper but needs a stronger video card",
      "Сколько строк в картинке. 240p - как на оригинальной консоли; больше - чётче, но нужна видеокарта мощнее",
      "Zeilen im Bild. 240p wie auf der Originalkonsole; mehr ist schärfer, braucht aber eine stärkere Grafikkarte",
      "Líneas de la imagen. 240p como en la consola original; más es más nítido, pero exige una tarjeta gráfica más potente",
      "Lignes de l'image. 240p comme sur la console d'origine ; plus, c'est plus net mais demande une carte graphique plus puissante",
      "Linhas da imagem. 240p como no console original; mais é mais nítido, mas exige uma placa de vídeo mais forte",
      "画面の走査線の数。240pはオリジナルのゲーム機と同じ。多いほど鮮明ですが、高性能なグラフィックカードが必要です",
      "画面的行数。240p 与原版主机相同；越高越清晰，但需要更强的显卡",
      "Linee dell'immagine. 240p come sulla console originale; di più è più nitido, ma serve una scheda video più potente",
      "عدد خطوط الصورة. 240p كما في الجهاز الأصلي؛ الأكثر أوضح لكنه يحتاج إلى بطاقة رسومات أقوى" },
    { "240p (PS1)", "240p (PS1)", "240p (PS1)", "240p (PS1)", "240p (PS1)", "240p (PS1)", "240p (PS1)", "240p (PS1)",
      "240p (PS1)", "240p (PS1)" },
    { "480p", "480p", "480p", "480p", "480p", "480p", "480p", "480p", "480p", "480p" },
    { "720p", "720p", "720p", "720p", "720p", "720p", "720p", "720p", "720p", "720p" },
    { "960p", "960p", "960p", "960p", "960p", "960p", "960p", "960p", "960p", "960p" },
    { "1200p", "1200p", "1200p", "1200p", "1200p", "1200p", "1200p", "1200p", "1200p", "1200p" },
    { "1440p (2K)", "1440p (2K)", "1440p (2K)", "1440p (2K)", "1440p (2K)", "1440p (2K)", "1440p (2K)", "1440p (2K)",
      "1440p (2K)", "1440p (2K)" },
    { "1680p", "1680p", "1680p", "1680p", "1680p", "1680p", "1680p", "1680p", "1680p", "1680p" },
    { "1920p", "1920p", "1920p", "1920p", "1920p", "1920p", "1920p", "1920p", "1920p", "1920p" },
    { "2160p (4K)", "2160p (4K)", "2160p (4K)", "2160p (4K)", "2160p (4K)", "2160p (4K)", "2160p (4K)", "2160p (4K)",
      "2160p (4K)", "2160p (4K)" },
    /* 15.09 ночь: соотношение сторон (вкладка SCREEN); 10.10.2026 - форма картинки, Auto - по окну, ультравайд */
    { "Aspect Ratio", "Соотношение сторон", "Seitenverhältnis", "Relación de aspecto", "Format d'image",
      "Proporção de tela", "アスペクト比", "画面比例", "Proporzioni", "نسبة الأبعاد" },
    { "Shape of the picture. Auto: the shape of your screen or window. 4:3: the whole game as on the original screen",
      "Форма картинки. Авто - по форме экрана или окна. 4:3 - вся игра как на экране оригинала",
      "Form des Bildes. Auto: wie Bildschirm oder Fenster. 4:3: das ganze Spiel wie im Original",
      "Forma de la imagen. Automático: la de tu pantalla o ventana. 4:3: todo el juego como en el original",
      "Forme de l'image. Auto : celle de l'écran ou de la fenêtre. 4:3 : tout le jeu comme à l'origine",
      "Formato da imagem. Automático: o da tela ou da janela. 4:3: o jogo inteiro como no original",
      "画面の形。自動:モニターまたはウィンドウに合わせる。4:3:ゲーム全体をオリジナル通りに表示",
      "画面形状。自动：与屏幕或窗口一致。4:3：整个游戏与原版一致",
      "Forma dell'immagine. Automatico: quella del tuo schermo o della finestra. 4:3: tutto il gioco come sullo schermo originale",
      "شكل الصورة. تلقائي: بشكل شاشتك أو نافذتك. 4:3: اللعبة كلها كما على الشاشة الأصلية" },
    { "Stretch Interface", "Растянуть интерфейс", "Oberfläche strecken", "Estirar interfaz", "Étirer l'interface",
      "Esticar interface", "インターフェースを引き伸ばす", "拉伸界面", "Allarga interfaccia", "تمديد الواجهة" },
    { "Menus, text and videos fill the whole width of a wide picture. Off: they keep the shape of the original screen",
      "Меню, текст и ролики на всю ширину широкой картинки. Выкл - в пропорциях экрана оригинала",
      "Menüs, Texte und Videos füllen die ganze Breite des breiten Bildes. Aus: sie behalten die Form des Originals",
      "Menús, textos y vídeos ocupan todo el ancho de la imagen ancha. No: conservan la forma de la pantalla original",
      "Menus, textes et vidéos occupent toute la largeur de l'image large. Non : ils gardent la forme de l'écran d'origine",
      "Menus, textos e vídeos ocupam toda a largura da imagem larga. Não: mantêm o formato da tela original",
      "メニュー、文字、ムービーをワイド画面の横幅いっぱいに表示。オフ:オリジナル画面の比率のまま",
      "菜单、文字和视频铺满宽画面的整个宽度。关：保持原版屏幕的比例",
      "Menu, testi e video occupano tutta la larghezza di un'immagine larga. No: mantengono la forma dello schermo originale",
      "تملأ القوائم والنصوص ومقاطع الفيديو عرض الصورة العريضة بالكامل. إيقاف: تحتفظ بشكل الشاشة الأصلية" },
    { "V-Sync", "Вертикальная синхронизация", "V-Sync", "Sincronización vertical", "Synchro verticale",
      "Sincronização vertical", "垂直同期", "垂直同步", "Sincronizzazione verticale", "المزامنة العمودية" },
    { "Locks the frame to the monitor, removing tearing", "Убирает разрывы картинки, привязывая кадр к монитору",
      "Koppelt das Bild an den Monitor und verhindert Tearing",
      "Sincroniza la imagen con el monitor y elimina el tearing",
      "Cale l'image sur l'écran et supprime le déchirement",
      "Sincroniza a imagem com o monitor e elimina o tearing",
      "フレームをモニターに同期させ、ティアリングを防ぎます", "将画面与显示器同步，消除画面撕裂",
      "Sincronizza i fotogrammi con il monitor ed elimina il tearing", "يزامن الإطارات مع الشاشة ويزيل تمزق الصورة" },
    /* 10.10.2026: частота кадров 30 / 60 / 120 (main.cpp scr.fps) */
    { "Frame Rate", "Частота кадров", "Bildrate", "Velocidad de fotogramas", "Fréquence d'images", "Taxa de quadros",
      "フレームレート", "帧率", "Frequenza dei fotogrammi", "معدل الإطارات" },
    /* 24.10.2026: частоты выше 120 - подсказка про монитор в общем виде */
    { "How many times a second the picture is updated. 30 as on the original console; above 60 needs a monitor with at least as many Hz",
      "Сколько раз в секунду обновляется картинка. 30 - как на оригинальной консоли; для частоты выше 60 нужен монитор не меньшей частоты",
      "Wie oft pro Sekunde das Bild erneuert wird. 30 wie auf der Originalkonsole; über 60 braucht einen Monitor mit mindestens so vielen Hz",
      "Cuántas veces por segundo se actualiza la imagen. 30 como en la consola original; más de 60 requiere un monitor de al menos esos Hz",
      "Nombre de mises à jour de l'image par seconde. 30 comme sur la console d'origine ; au-delà de 60, il faut un écran d'au moins autant de Hz",
      "Quantas vezes por segundo a imagem é atualizada. 30 como no console original; acima de 60 exige um monitor de pelo menos tantos Hz",
      "1秒間に画面を更新する回数。30はオリジナルのゲーム機と同じ。60を超える値には、それ以上のHzのモニターが必要です",
      "画面每秒更新的次数。30 与原版主机相同；高于 60 需要刷新率不低于该值的显示器",
      "Quante volte al secondo si aggiorna l'immagine. 30 come sulla console originale; sopra 60 serve un monitor con almeno altrettanti Hz",
      "عدد مرات تحديث الصورة في الثانية. 30 كما في الجهاز الأصلي؛ أكثر من 60 يتطلب شاشة لا يقل ترددها (Hz) عن ذلك" },
    { "30 FPS", "30 FPS", "30 FPS", "30 FPS", "30 FPS", "30 FPS", "30 FPS", "30 FPS", "30 FPS", "30 FPS" },
    { "60 FPS", "60 FPS", "60 FPS", "60 FPS", "60 FPS", "60 FPS", "60 FPS", "60 FPS", "60 FPS", "60 FPS" },
    { "120 FPS", "120 FPS", "120 FPS", "120 FPS", "120 FPS", "120 FPS", "120 FPS", "120 FPS", "120 FPS", "120 FPS" },
    { "144 FPS", "144 FPS", "144 FPS", "144 FPS", "144 FPS", "144 FPS", "144 FPS", "144 FPS", "144 FPS", "144 FPS" },
    { "165 FPS", "165 FPS", "165 FPS", "165 FPS", "165 FPS", "165 FPS", "165 FPS", "165 FPS", "165 FPS", "165 FPS" },
    { "240 FPS", "240 FPS", "240 FPS", "240 FPS", "240 FPS", "240 FPS", "240 FPS", "240 FPS", "240 FPS", "240 FPS" },
    /* 25.10.2026 вечер: частоты выше 240 (main.cpp FR_N) */
    { "300 FPS", "300 FPS", "300 FPS", "300 FPS", "300 FPS", "300 FPS", "300 FPS", "300 FPS", "300 FPS", "300 FPS" },
    { "360 FPS", "360 FPS", "360 FPS", "360 FPS", "360 FPS", "360 FPS", "360 FPS", "360 FPS", "360 FPS", "360 FPS" },
    { "480 FPS", "480 FPS", "480 FPS", "480 FPS", "480 FPS", "480 FPS", "480 FPS", "480 FPS", "480 FPS", "480 FPS" },
    { "1000 FPS", "1000 FPS", "1000 FPS", "1000 FPS", "1000 FPS", "1000 FPS", "1000 FPS", "1000 FPS", "1000 FPS",
      "1000 FPS" },
    { "75 FPS", "75 FPS", "75 FPS", "75 FPS", "75 FPS", "75 FPS", "75 FPS", "75 FPS", "75 FPS", "75 FPS" },
    { "100 FPS", "100 FPS", "100 FPS", "100 FPS", "100 FPS", "100 FPS", "100 FPS", "100 FPS", "100 FPS", "100 FPS" },
    { "180 FPS", "180 FPS", "180 FPS", "180 FPS", "180 FPS", "180 FPS", "180 FPS", "180 FPS", "180 FPS", "180 FPS" },
    /* 24.10.2026: режим частоты кадров (main.cpp scr.frmode) */
    { "Frame Rate Mode", "Режим частоты кадров", "Bildratenmodus", "Modo de fotogramas", "Mode de fréquence", "Modo de quadros",
      "フレームレートモード", "帧率模式", "Modalità frequenza", "وضع معدل الإطارات" },
    { "Fixed: exactly as many pictures a second as chosen, also when nothing moves. Dynamic: extra pictures only while the camera moves",
      "Фиксированный: ровно столько картинок в секунду, сколько выбрано, даже когда ничего не движется. Динамический: дополнительные картинки - только когда движется камера",
      "Fest: genau so viele Bilder pro Sekunde wie gewählt, auch wenn sich nichts bewegt. Dynamisch: zusätzliche Bilder nur, während sich die Kamera bewegt",
      "Fijo: exactamente tantas imágenes por segundo como las elegidas, también cuando nada se mueve. Dinámico: imágenes extra solo mientras la cámara se mueve",
      "Fixe : exactement autant d'images par seconde que choisi, même quand rien ne bouge. Dynamique : images supplémentaires seulement quand la caméra bouge",
      "Fixo: exatamente tantas imagens por segundo quanto o escolhido, mesmo quando nada se move. Dinâmico: imagens extras só enquanto a câmera se move",
      "固定：何も動いていないときも、選んだ回数どおりに画面を更新します。可変：カメラが動いているときだけ追加の画面を描きます",
      "固定：即使画面静止，也按所选次数每秒更新画面。动态：只在镜头移动时绘制额外画面",
      "Fissa: esattamente tante immagini al secondo quante scelte, anche quando nulla si muove. Dinamica: immagini extra solo mentre la telecamera si muove",
      "ثابت: عدد الصور في الثانية كما اخترته تماما، حتى عندما لا يتحرك شيء. ديناميكي: صور إضافية فقط أثناء حركة الكاميرا" },
    { "Fixed", "Фиксированный", "Fest", "Fijo", "Fixe", "Fixo", "固定", "固定", "Fissa", "ثابت" },
    { "Dynamic", "Динамический", "Dynamisch", "Dinámico", "Dynamique", "Dinâmico", "可変", "动态", "Dinamica", "ديناميكي" },
    /* 24.10.2026: счётчик кадров (main.cpp scr.fpsctr) */
    { "FPS Counter", "Счётчик кадров", "FPS-Anzeige", "Contador de FPS", "Compteur de FPS", "Contador de FPS",
      "FPSカウンター", "帧率显示", "Contatore FPS", "عداد الإطارات" },
    { "Shows how many pictures a second reach the screen, in its top left corner",
      "Показывает в левом верхнем углу экрана, сколько картинок в секунду на него выводится",
      "Zeigt oben links an, wie viele Bilder pro Sekunde auf dem Bildschirm ankommen",
      "Muestra en la esquina superior izquierda cuántas imágenes por segundo llegan a la pantalla",
      "Affiche en haut à gauche combien d'images par seconde arrivent à l'écran",
      "Mostra no canto superior esquerdo quantas imagens por segundo chegam à tela",
      "1秒間に画面に届く画像の数を左上に表示します",
      "在屏幕左上角显示每秒送到屏幕的画面数",
      "Mostra in alto a sinistra quante immagini al secondo arrivano sullo schermo",
      "يعرض عدد الصور التي تصل إلى الشاشة في الثانية، في زاويتها العلوية اليسرى" },
    { "Brightness", "Яркость", "Helligkeit", "Brillo", "Luminosité", "Brilho", "明るさ", "亮度", "Luminosità", "السطوع" },
    { "Makes the whole picture lighter or darker", "Светлее или темнее общая картинка",
      "Macht das ganze Bild heller oder dunkler", "Aclara u oscurece toda la imagen",
      "Éclaircit ou assombrit toute l'image", "Deixa a imagem inteira mais clara ou mais escura",
      "画面全体を明るく、または暗くします", "使整个画面更亮或更暗", "Schiarisce o scurisce tutta l'immagine", "يجعل الصورة كلها أفتح أو أغمق" },
    { "Mouse Sensitivity", "Чувствительность мыши", "Mausempfindlichkeit", "Sensibilidad del ratón",
      "Sensibilité de la souris", "Sensibilidade do mouse", "マウス感度", "鼠标灵敏度", "Sensibilità del mouse",
      "حساسية الماوس" },
    { "How fast the mouse turns the camera", "Скорость поворота камеры мышью",
      "Wie schnell die Maus die Kamera dreht", "Velocidad con la que el ratón gira la cámara",
      "Vitesse à laquelle la souris tourne la caméra", "Velocidade com que o mouse gira a câmera",
      "マウスでカメラを回す速さ", "鼠标转动镜头的速度", "Velocità con cui il mouse ruota la telecamera", "سرعة تدوير الماوس للكاميرا" },
    { "Mouse Aim Sensitivity", "Чувствительность мыши в прицеле", "Mausempfindlichkeit beim Zielen",
      "Sensibilidad del ratón al apuntar", "Sensibilité de la souris en visée", "Sensibilidade do mouse ao mirar",
      "エイム時のマウス感度", "瞄准时鼠标灵敏度", "Sensibilità del mouse in mira", "حساسية الماوس أثناء التصويب" },
    { "Mouse speed while the weapon is raised", "Скорость мыши, пока оружие поднято",
      "Mausgeschwindigkeit bei gehobener Waffe", "Velocidad del ratón con el arma en alto",
      "Vitesse de la souris arme levée", "Velocidade do mouse com a arma erguida",
      "武器を構えている間のマウスの速さ", "举起武器时的鼠标速度", "Velocità del mouse con l'arma alzata", "سرعة الماوس أثناء رفع السلاح" },
    { "Stick Sensitivity", "Чувствительность стика", "Stick-Empfindlichkeit", "Sensibilidad del stick",
      "Sensibilité du stick", "Sensibilidade do analógico", "スティック感度", "摇杆灵敏度", "Sensibilità dello stick",
      "حساسية العصا" },
    { "How fast the right stick turns the camera", "Скорость поворота камеры правым стиком",
      "Wie schnell der rechte Stick die Kamera dreht", "Velocidad con la que el stick derecho gira la cámara",
      "Vitesse à laquelle le stick droit tourne la caméra", "Velocidade com que o analógico direito gira a câmera",
      "右スティックでカメラを回す速さ", "右摇杆转动镜头的速度", "Velocità con cui lo stick destro ruota la telecamera",
      "سرعة تدوير العصا اليمنى للكاميرا" },
    { "Stick Aim Sensitivity", "Чувствительность стика в прицеле", "Stick-Empfindlichkeit beim Zielen",
      "Sensibilidad del stick al apuntar", "Sensibilité du stick en visée", "Sensibilidade do analógico ao mirar",
      "エイム時のスティック感度", "瞄准时摇杆灵敏度", "Sensibilità dello stick in mira", "حساسية العصا أثناء التصويب" },
    { "Right stick speed while the weapon is raised", "Скорость правого стика, пока оружие поднято",
      "Geschwindigkeit des rechten Sticks bei gehobener Waffe", "Velocidad del stick derecho con el arma en alto",
      "Vitesse du stick droit arme levée", "Velocidade do analógico direito com a arma erguida",
      "武器を構えている間の右スティックの速さ", "举起武器时的右摇杆速度", "Velocità dello stick destro con l'arma alzata",
      "سرعة العصا اليمنى أثناء رفع السلاح" },
    { "Invert Horizontal", "Инверсия по горизонтали", "Horizontal invertieren", "Invertir eje horizontal",
      "Inverser l'axe horizontal", "Inverter eixo horizontal", "左右反転", "水平反转", "Inverti asse orizzontale",
      "عكس المحور الأفقي" },
    { "The mouse and the right stick turn the camera left and right the other way",
      "Мышь и правый стик поворачивают камеру влево-вправо в обратную сторону",
      "Maus und rechter Stick drehen die Kamera nach links und rechts andersherum",
      "El ratón y el stick derecho giran la cámara a izquierda y derecha al revés",
      "La souris et le stick droit tournent la caméra à gauche et à droite dans l'autre sens",
      "O mouse e o analógico direito giram a câmera para os lados ao contrário",
      "マウスと右スティックでのカメラの左右の向きを反転します", "鼠标和右摇杆左右转动镜头的方向反转",
      "Il mouse e lo stick destro ruotano la telecamera a sinistra e a destra al contrario",
      "يدير الماوس والعصا اليمنى الكاميرا يمينا ويسارا بالاتجاه المعاكس" },
    { "Invert Vertical", "Инверсия по вертикали", "Vertikal invertieren", "Invertir eje vertical",
      "Inverser l'axe vertical", "Inverter eixo vertical", "上下反転", "垂直反转", "Inverti asse verticale",
      "عكس المحور العمودي" },
    { "The mouse and the right stick tilt the camera up and down the other way",
      "Мышь и правый стик наклоняют камеру вверх-вниз в обратную сторону",
      "Maus und rechter Stick neigen die Kamera nach oben und unten andersherum",
      "El ratón y el stick derecho inclinan la cámara arriba y abajo al revés",
      "La souris et le stick droit inclinent la caméra en haut et en bas dans l'autre sens",
      "O mouse e o analógico direito inclinam a câmera para cima e para baixo ao contrário",
      "マウスと右スティックでのカメラの上下の向きを反転します", "鼠标和右摇杆上下转动镜头的方向反转",
      "Il mouse e lo stick destro inclinano la telecamera in alto e in basso al contrario",
      "يحرك الماوس والعصا اليمنى الكاميرا لأعلى ولأسفل بالاتجاه المعاكس" },
    { "Camera Distance", "Дальность камеры", "Kameraabstand", "Distancia de la cámara", "Distance de la caméra",
      "Distância da câmera", "カメラ距離", "镜头距离", "Distanza della telecamera", "مسافة الكاميرا" },
    { "How far the camera sits behind Regina", "Насколько далеко камера стоит за Региной",
      "Wie weit die Kamera hinter Regina ist", "A qué distancia queda la cámara detrás de Regina",
      "Distance entre la caméra et Regina", "A que distância a câmera fica atrás de Regina",
      "カメラがレジーナの後ろにどれだけ離れるか", "镜头在瑞吉娜身后多远", "A che distanza sta la telecamera dietro Regina",
      "مدى بعد الكاميرا خلف ريجينا" },
    /* ⭐ 11.11.2026: угол обзора нашей камеры (main.cpp cam.fov) */
    { "Field of View", "Угол обзора", "Sichtfeld", "Campo de visión", "Champ de vision", "Campo de visão", "視野角", "视野",
      "Campo visivo", "مجال الرؤية" },
    { "How wide the camera sees, in degrees across a 16:9 screen; 67 is the usual. Cutscenes and the Original game type keep the game's own view",
      "Насколько широко видит камера, в градусах по ширине экрана 16:9; 67 - как обычно. В катсценах и в оригинальном типе игры - угол самой игры",
      "Wie weit die Kamera sieht, in Grad über die Breite eines 16:9-Bildschirms; 67 ist der Standard. Zwischensequenzen und die originale Spielart behalten die Sicht des Spiels",
      "Cuánto abarca la cámara, en grados a lo ancho de una pantalla 16:9; 67 es lo habitual. Las escenas y el tipo de juego original mantienen la vista del juego",
      "Largeur du champ de la caméra, en degrés sur la largeur d'un écran 16:9 ; 67 est la valeur habituelle. Les cinématiques et le type de jeu original gardent la vue du jeu",
      "Quanto a câmera abrange, em graus na largura de uma tela 16:9; 67 é o padrão. As cenas e o tipo de jogo original mantêm a visão do jogo",
      "カメラの見える広さ(16:9画面の横幅での角度)。67が通常です。カットシーンとオリジナルタイプではゲーム本来の視野のままです",
      "镜头可见的范围，以16:9屏幕宽度上的角度计；67为默认。过场动画和原版类型保持游戏自身的视野",
      "Quanto vede la telecamera, in gradi sulla larghezza di uno schermo 16:9; 67 è il valore abituale. Le scene di intermezzo e il tipo Originale mantengono la visuale del gioco",
      "مدى اتساع رؤية الكاميرا، بالدرجات على عرض شاشة 16:9؛ القيمة المعتادة 67. تحتفظ المشاهد السينمائية والنمط الأصلي بزاوية رؤية اللعبة نفسها" },
    /* 10.10.2026: смещение камеры вбок и по высоте (main.cpp cam.side, cam.up) */
    { "Camera Side Offset", "Смещение камеры вбок", "Kameraversatz seitlich", "Desplazamiento lateral de la cámara",
      "Décalage latéral de la caméra", "Deslocamento lateral da câmera", "カメラの左右オフセット", "镜头左右偏移",
      "Spostamento laterale telecamera", "إزاحة الكاميرا الجانبية" },
    { "Moves the camera to the left (minus) or right of Regina; at 0% she is in the middle",
      "Сдвигает камеру влево (минус) или вправо от Регины; при 0% она посередине",
      "Verschiebt die Kamera nach links (minus) oder rechts von Regina; bei 0% ist sie in der Mitte",
      "Mueve la cámara a la izquierda (menos) o a la derecha de Regina; con 0% queda en el centro",
      "Décale la caméra à gauche (moins) ou à droite de Regina ; à 0% elle est au centre",
      "Move a câmera para a esquerda (menos) ou para a direita de Regina; em 0% ela fica no centro",
      "カメラをレジーナの左（マイナス）または右へずらします。0% で中央になります",
      "将镜头移到瑞吉娜左侧（负值）或右侧；0% 时她在画面中央",
      "Sposta la telecamera a sinistra (meno) o a destra di Regina; con 0% lei è al centro",
      "يحرك الكاميرا إلى يسار ريجينا (سالب) أو يمينها؛ عند 0% تكون في المنتصف" },
    { "Camera Height Offset", "Смещение камеры по высоте", "Kameraversatz in der Höhe", "Desplazamiento vertical de la cámara",
      "Décalage vertical de la caméra", "Deslocamento vertical da câmera", "カメラの上下オフセット", "镜头上下偏移",
      "Spostamento verticale telecamera", "إزاحة ارتفاع الكاميرا" },
    { "Moves the camera up (plus) or down (minus); 0% is the usual height",
      "Поднимает (плюс) или опускает (минус) камеру; 0% - обычная высота",
      "Hebt (plus) oder senkt (minus) die Kamera; 0% ist die übliche Höhe",
      "Sube (más) o baja (menos) la cámara; 0% es la altura habitual",
      "Monte (plus) ou descend (moins) la caméra ; 0% est la hauteur habituelle",
      "Sobe (mais) ou desce (menos) a câmera; 0% é a altura normal",
      "カメラを上（プラス）または下（マイナス）へ動かします。0% が通常の高さです",
      "升高（正值）或降低（负值）镜头；0% 为默认高度", "Alza (più) o abbassa (meno) la telecamera; 0% è l'altezza normale",
      "يرفع الكاميرا (موجب) أو يخفضها (سالب)؛ 0% هو الارتفاع المعتاد" },
    /* 19.10.2026: отъезд камеры в прицеле и при беге (main.cpp cam.aimdist, cam.rundist) */
    { "Aim Camera Distance", "Дальность камеры в прицеле", "Kameraabstand beim Zielen", "Distancia de la cámara al apuntar",
      "Distance de la caméra en visée", "Distância da câmera ao mirar", "照準時のカメラ距離", "瞄准时的镜头距离",
      "Distanza telecamera in mira", "مسافة كاميرا التصويب" },
    { "How far the camera sits behind Regina while she aims; 100% is the usual, at 0% it is at her head",
      "Насколько далеко камера стоит за Региной, когда она целится; 100% - как обычно, при 0% камера у её головы",
      "Wie weit die Kamera beim Zielen hinter Regina ist; 100% ist üblich, bei 0% ist sie an ihrem Kopf",
      "A qué distancia queda la cámara detrás de Regina al apuntar; 100% es lo habitual, con 0% queda junto a su cabeza",
      "Distance entre la caméra et Regina pendant la visée ; 100% est la valeur habituelle, à 0% elle est à sa tête",
      "A que distância a câmera fica atrás de Regina ao mirar; 100% é o normal, em 0% ela fica junto à cabeça dela",
      "照準中にカメラがレジーナの後ろにどれだけ離れるか。100% が通常、0% で頭の位置になります",
      "瞄准时镜头在瑞吉娜身后多远；100% 为默认，0% 时镜头在她头部",
      "A che distanza sta la telecamera dietro Regina quando mira; 100% è il valore normale, con 0% è vicino alla sua testa",
      "مدى بعد الكاميرا خلف ريجينا أثناء التصويب؛ 100% هو المعتاد، وعند 0% تكون عند رأسها" },
    { "Run Camera Pull-Back", "Отъезд камеры при беге", "Kamera-Rückzug beim Rennen", "Alejamiento de la cámara al correr",
      "Recul de la caméra en course", "Afastamento da câmera ao correr", "走行時のカメラの引き", "奔跑时镜头后拉",
      "Arretramento telecamera in corsa", "تراجع الكاميرا أثناء الركض" },
    { "How much further back the camera moves while Regina runs; 100% is the usual, at 0% it stays as when she walks",
      "Насколько дальше отъезжает камера, когда Регина бежит; 100% - как обычно, при 0% она остаётся как при ходьбе",
      "Wie weit die Kamera zurückweicht, wenn Regina rennt; 100% ist üblich, bei 0% bleibt sie wie beim Gehen",
      "Cuánto se aleja la cámara cuando Regina corre; 100% es lo habitual, con 0% se queda como al caminar",
      "De combien la caméra recule quand Regina court ; 100% est la valeur habituelle, à 0% elle reste comme à la marche",
      "Quanto a câmera se afasta quando Regina corre; 100% é o normal, em 0% ela fica como ao andar",
      "レジーナが走るときにカメラがどれだけ下がるか。100% が通常、0% で歩くときと同じ位置になります",
      "瑞吉娜奔跑时镜头后拉多少；100% 为默认，0% 时与行走时相同",
      "Quanto si allontana la telecamera quando Regina corre; 100% è il valore normale, con 0% resta come quando cammina",
      "مقدار ابتعاد الكاميرا إلى الخلف أثناء ركض ريجينا؛ 100% هو المعتاد، وعند 0% تبقى كما في المشي" },
    /* 03.11.2026: CAMERA -> Camera Collision, Collision Size, Collision Return Delay / Speed (main.cpp cam.coll*) */
    { "Camera Collision", "Столкновения камеры", "Kamerakollision", "Colisión de la cámara",
      "Collision de la caméra", "Colisão da câmera", "カメラの衝突判定", "镜头碰撞",
      "Collisione telecamera", "تصادم الكاميرا" },
    { "On: walls push the camera closer to Regina. Off: the camera passes through walls and keeps its distance",
      "Вкл - стены придвигают камеру к Регине. Выкл - камера проходит сквозь стены и держит свою дальность",
      "An: Wände schieben die Kamera näher an Regina. Aus: Die Kamera geht durch Wände und hält ihren Abstand",
      "Sí: las paredes acercan la cámara a Regina. No: la cámara atraviesa las paredes y mantiene su distancia",
      "Oui : les murs rapprochent la caméra de Regina. Non : la caméra traverse les murs et garde sa distance",
      "Sim: as paredes aproximam a câmera de Regina. Não: a câmera atravessa as paredes e mantém a distância",
      "オン:壁に当たるとカメラがレジーナに寄ります。オフ:カメラは壁をすり抜け、距離を保ちます",
      "开：墙壁会把镜头推近瑞吉娜。关：镜头穿过墙壁并保持距离",
      "Sì: i muri avvicinano la telecamera a Regina. No: la telecamera attraversa i muri e mantiene la distanza",
      "تشغيل: تدفع الجدران الكاميرا نحو ريجينا. إيقاف: تمر الكاميرا عبر الجدران وتحافظ على مسافتها" },
    { "Collision Size", "Размер коллизии", "Kollisionsgröße", "Tamaño de colisión",
      "Taille de collision", "Tamanho da colisão", "衝突判定の大きさ", "碰撞体大小",
      "Dimensione collisione", "حجم التصادم" },
    { "How much room the camera keeps from walls. Less: it gets closer to walls and comes up to Regina less often. 100%: as in earlier versions",
      "Какой зазор камера держит до стен. Меньше - она подходит ближе к стенам и реже придвигается к Регине. 100% - как в прежних версиях",
      "Wie viel Abstand die Kamera zu Wänden hält. Weniger: Sie kommt näher an Wände und rückt seltener an Regina heran. 100%: wie in früheren Versionen",
      "Cuánto espacio deja la cámara hasta las paredes. Menos: se acerca más a las paredes y se pega a Regina con menos frecuencia. 100%: como en versiones anteriores",
      "L'espace que la caméra garde avec les murs. Moins : elle s'approche des murs et se colle moins souvent à Regina. 100% : comme dans les versions précédentes",
      "Quanto espaço a câmera mantém das paredes. Menos: ela chega mais perto das paredes e encosta em Regina com menos frequência. 100%: como nas versões anteriores",
      "カメラが壁からどれだけ離れるか。小さいほど壁に近づけ、レジーナに寄ることが減ります。100% は以前のバージョンと同じです",
      "镜头与墙壁保持的距离。越小越能靠近墙壁，也越少贴近瑞吉娜。100% 与旧版本相同",
      "Quanto spazio la telecamera lascia dai muri. Meno: si avvicina di più ai muri e si stringe su Regina meno spesso. 100%: come nelle versioni precedenti",
      "المسافة التي تتركها الكاميرا عن الجدران. أقل: تقترب أكثر من الجدران وتقترب من ريجينا أقل. 100%: كما في الإصدارات السابقة" },
    { "Collision Return Delay", "Пауза перед отъездом", "Rückkehrverzögerung", "Retardo de regreso",
      "Délai de retour", "Atraso do retorno", "戻りの待ち時間", "回退延迟",
      "Ritardo del ritorno", "مهلة العودة" },
    { "How long the camera waits after a wall before it moves back out; 100% is the usual, at 0% it does not wait",
      "Сколько камера ждёт после стены, прежде чем отъехать обратно; 100% - как обычно, при 0% она не ждёт",
      "Wie lange die Kamera nach einer Wand wartet, bevor sie zurückfährt; 100% ist üblich, bei 0% wartet sie nicht",
      "Cuánto espera la cámara tras una pared antes de volver a alejarse; 100% es lo habitual, con 0% no espera",
      "Combien de temps la caméra attend après un mur avant de reculer ; 100% est la valeur habituelle, à 0% elle n'attend pas",
      "Quanto a câmera espera depois de uma parede antes de se afastar de novo; 100% é o normal, em 0% ela não espera",
      "壁に当たった後、カメラが元の距離へ戻り始めるまでの待ち時間。100% が通常、0% で待ちません",
      "镜头碰到墙后等待多久再退回；100% 为默认，0% 时不等待",
      "Quanto aspetta la telecamera dopo un muro prima di tornare indietro; 100% è il valore normale, con 0% non aspetta",
      "كم تنتظر الكاميرا بعد الجدار قبل أن تبتعد مجددا؛ 100% هو المعتاد، وعند 0% لا تنتظر" },
    { "Collision Return Speed", "Скорость отъезда", "Rückkehrgeschwindigkeit", "Velocidad de regreso",
      "Vitesse de retour", "Velocidade do retorno", "戻りの速さ", "回退速度",
      "Velocità del ritorno", "سرعة العودة" },
    { "How fast the camera moves back out after a wall; 100% is the usual. Instant: at once",
      "Как быстро камера отъезжает обратно после стены; 100% - как обычно. Мгновенно - сразу",
      "Wie schnell die Kamera nach einer Wand zurückfährt; 100% ist üblich. Sofort: auf der Stelle",
      "Qué tan rápido se aleja la cámara tras una pared; 100% es lo habitual. Instantáneo: al momento",
      "À quelle vitesse la caméra recule après un mur ; 100% est la valeur habituelle. Instantané : tout de suite",
      "Quão rápido a câmera se afasta depois de uma parede; 100% é o normal. Instantâneo: na hora",
      "壁に当たった後、カメラが元の距離へ戻る速さ。100% が通常、即時ですぐに戻ります",
      "镜头碰到墙后退回的速度；100% 为默认。即时：立刻退回",
      "Quanto velocemente la telecamera torna indietro dopo un muro; 100% è il valore normale. Istantaneo: subito",
      "مدى سرعة ابتعاد الكاميرا بعد الجدار؛ 100% هو المعتاد. فوري: في الحال" },
    { "Instant", "Мгновенно", "Sofort", "Instantáneo", "Instantané", "Instantâneo", "即時", "即时", "Istantaneo", "فوري" },
    /* 19.10.2026 вечер: CAMERA -> Hide Regina */
    { "Hide Regina", "Скрыть Регину", "Regina ausblenden", "Ocultar a Regina",
      "Masquer Regina", "Ocultar Regina", "レジーナを非表示", "隐藏瑞吉娜", "Nascondi Regina", "إخفاء ريجينا" },
    { "Regina, the weapon in her hand and her shadow are not drawn while you play; in cutscenes she is shown",
      "Во время игры не рисуются Регина, оружие в её руке и её тень; в катсценах она видна",
      "Regina, die Waffe in ihrer Hand und ihr Schatten werden beim Spielen nicht gezeichnet; in Zwischensequenzen ist sie zu sehen",
      "Regina, el arma en su mano y su sombra no se dibujan mientras juegas; en las escenas se muestra",
      "Regina, l'arme dans sa main et son ombre ne sont pas affichées pendant le jeu ; dans les cinématiques elle est visible",
      "Regina, a arma na mão dela e a sombra dela não são desenhadas durante o jogo; nas cenas ela aparece",
      "プレイ中はレジーナ、手に持つ武器、影を表示しません。カットシーンでは表示されます",
      "游戏中不绘制瑞吉娜、她手中的武器和她的影子；过场动画中她会显示",
      "Regina, l'arma che impugna e la sua ombra non vengono disegnate mentre giochi; nelle scene di intermezzo è visibile",
      "لا ترسم ريجينا ولا السلاح في يدها ولا ظلها أثناء اللعب؛ وتظهر في المشاهد السينمائية" },
    { "Controls Layout", "Раскладка управления", "Tastenbelegung", "Esquema de controles", "Schéma des commandes",
      "Esquema de controles", "操作方法", "按键布局", "Schema dei comandi", "مخطط التحكم" },
    { "Gamepad and keyboard buttons on one screen", "Кнопки геймпада и клавиатуры на одном экране",
      "Gamepad- und Tastaturbelegung auf einen Blick", "Botones del mando y del teclado en una pantalla",
      "Boutons de la manette et du clavier sur un seul écran", "Botões do controle e do teclado em uma tela",
      "ゲームパッドとキーボードの操作を一画面で", "手柄和键盘按键一览", "Tasti del controller e della tastiera in un'unica schermata",
      "أزرار وحدة التحكم ولوحة المفاتيح في شاشة واحدة" },
    /* 03.12.2026: GAME -> Hard Mode (main.cpp g_opt_table, memory.c HARD MODE) */
    { "Hard Mode", "Сложный режим", "Schwerer Modus", "Modo difícil", "Mode difficile", "Modo difícil", "ハードモード", "困难模式",
      "Modalità difficile", "الوضع الصعب" },
    { "Regina takes more damage, the dinosaurs need more hits, and there are no quicksaves: only the game's own save rooms. Off: as in the original game",
      "Регина получает больше урона, динозаврам нужно больше попаданий, быстрых сохранений нет - только комнаты сохранения самой игры. Выкл - как в оригинальной игре",
      "Regina erleidet mehr Schaden, die Dinosaurier brauchen mehr Treffer, und es gibt keine Schnellspeicherstände - nur die Speicherräume des Spiels. Aus: wie im Originalspiel",
      "Regina recibe más daño, los dinosaurios necesitan más impactos y no hay guardados rápidos: solo las salas de guardado del juego. No: como en el juego original",
      "Regina subit plus de dégâts, les dinosaures encaissent plus de tirs et il n'y a pas de sauvegardes rapides : seulement les salles de sauvegarde du jeu. Non : comme dans le jeu d'origine",
      "Regina sofre mais dano, os dinossauros precisam de mais tiros e não há salvamentos rápidos: apenas as salas de salvamento do jogo. Não: como no jogo original",
      "レジーナの受けるダメージが増え、恐竜を倒すにはより多くの攻撃が必要です。クイックセーブ・ロードはなく、ゲームのセーブ部屋のみ。オフ:オリジナル版と同じ",
      "瑞吉娜受到的伤害更多，恐龙需要更多攻击才能倒下，并且没有快速存读档，只能在游戏自带的存档室存档。关：与原版游戏相同",
      "Regina subisce più danni, i dinosauri richiedono più colpi e non ci sono salvataggi rapidi: solo le stanze di salvataggio del gioco. No: come nel gioco originale",
      "تتلقى ريجينا ضررا أكبر، وتحتاج الديناصورات إلى ضربات أكثر، ولا يوجد حفظ سريع: غرف الحفظ في اللعبة فقط. إيقاف: كما في اللعبة الأصلية" },
    /* 15.09 вечер: «Control Type» стал «Game Type» на вкладке GAME */
    { "Game Type", "Тип игры", "Spielart", "Tipo de juego", "Type de jeu", "Tipo de jogo", "ゲームタイプ", "游戏类型",
      "Tipo di gioco", "نمط اللعب" },
    { "Modern: the camera follows over Regina's shoulder and she aims with the crosshair. Original: the fixed camera angles and the aiming of the original game",
      "Современный - камера из-за плеча, Регина целится по перекрестию. Оригинальный - родные ракурсы и прицеливание оригинальной игры",
      "Modern: Die Kamera folgt über Reginas Schulter, sie zielt mit dem Fadenkreuz. Original: die festen Kamerawinkel und das Zielen des Originalspiels",
      "Moderno: la cámara va sobre el hombro de Regina y ella apunta con la retícula. Original: los ángulos fijos y la puntería del juego original",
      "Moderne : la caméra suit Regina par-dessus l'épaule et elle vise avec le réticule. Original : les angles fixes et la visée du jeu d'origine",
      "Moderno: a câmera segue sobre o ombro de Regina e ela mira com a retícula. Original: os ângulos fixos e a mira do jogo original",
      "モダン:レジーナの肩越しにカメラが追い、照準で狙います。オリジナル:オリジナル版の固定カメラと狙い方",
      "现代：镜头越过瑞吉娜的肩膀跟随，她用准星瞄准。原版：原版游戏的固定镜头和瞄准方式",
      "Moderno: la telecamera segue Regina da sopra la spalla e lei mira con il mirino. Originale: le inquadrature fisse e la mira del gioco originale",
      "حديث: تتبع الكاميرا ريجينا من فوق كتفها وتصوب بعلامة التصويب. أصلي: زوايا الكاميرا الثابتة والتصويب كما في اللعبة الأصلية" },
    { "Camera",
      "По камере",
      "Kamera",
      "Cámara",
      "Caméra",
      "Câmera",
      "カメラ基準",
      "镜头方向", "Telecamera", "الكاميرا" },
    /* 21.10 вечер: значение строки «Movement Type» («Тип управления») - род мужской, как у «Современный» */
    { "Movement Type", "Тип управления", "Bewegungsart", "Tipo de movimiento", "Type de déplacement", "Tipo de movimento",
      "移動タイプ", "移动方式", "Tipo di movimento", "نوع الحركة" },
    { "Tank",
      "Танковый",
      "Panzersteuerung",
      "Tanque",
      "Tank",
      "Tanque",
      "ラジコン操作",
      "坦克式", "Carro armato", "دبابة" },
    { "RE4",
      "RE4",
      "RE4",
      "RE4",
      "RE4",
      "RE4",
      "RE4",
      "RE4", "RE4", "RE4" },
    { "Directions follow the camera: Regina goes where you push on the screen and turns quickly",
      "Направления - от камеры: Регина идёт туда, куда вы жмёте на экране, и быстро поворачивается",
      "Richtungen folgen der Kamera: Regina geht dorthin, wohin Sie auf dem Bildschirm drücken, und dreht sich schnell",
      "Las direcciones siguen a la cámara: Regina va hacia donde empujas en la pantalla y gira rápido",
      "Les directions suivent la caméra : Regina va là où vous poussez à l'écran et se tourne vite",
      "As direções seguem a câmera: Regina vai para onde você aponta na tela e vira rápido",
      "方向はカメラ基準:画面上で押した方向へレジーナが進み、素早く向きを変えます",
      "方向以镜头为准：按向屏幕上的哪个方向，瑞吉娜就走向哪里，并迅速转身",
      "Le direzioni seguono la telecamera: Regina va dove spingi sullo schermo e si gira rapidamente",
      "الاتجاهات تتبع الكاميرا: تتجه ريجينا إلى حيث توجهها على الشاشة وتستدير بسرعة" },
    /* 20.10.2026: без фразы про камеру за спиной - в Modern + Tank она больше сама не заходит (main.cpp dc_tank_cam_follow) */
    { "As in the original game: up and down walk Regina forward and back, left and right turn her",
      "Как в оригинальной игре: вверх и вниз - Регина идёт вперёд и назад, влево и вправо - поворачивается",
      "Wie im Originalspiel: Hoch und runter lassen Regina vor- und zurückgehen, links und rechts drehen sie",
      "Como en el juego original: arriba y abajo hacen que Regina avance y retroceda, izquierda y derecha la giran",
      "Comme dans le jeu d'origine : haut et bas font avancer et reculer Regina, gauche et droite la font pivoter",
      "Como no jogo original: cima e baixo fazem Regina andar para frente e para trás, esquerda e direita a giram",
      "オリジナル版と同じ:上下で前進・後退、左右で向きを変えます",
      "与原版相同：上下键让瑞吉娜前进和后退，左右键让她转身",
      "Come nel gioco originale: su e giù fanno avanzare e indietreggiare Regina, sinistra e destra la fanno girare",
      "كما في اللعبة الأصلية: الأعلى والأسفل يحركان ريجينا للأمام والخلف، واليسار واليمين يديرانها" },
    /* 09.12.2026: строка «Weapon Damage» («Урон оружия») - род мужской, как у «Современный» / «Оригинальный» */
    { "Weapon Damage", "Урон оружия", "Waffenschaden", "Daño de las armas", "Dégâts des armes", "Dano das armas",
      "武器のダメージ", "武器伤害", "Danni delle armi", "ضرر الأسلحة" },
    { "The shotgun hits harder up close and weaker far away, a grenade blast also hurts the dinosaurs near it. In the Modern game type a steady aim adds damage",
      "Дробовик бьёт сильнее вблизи и слабее издалека, взрыв гранаты ранит и динозавров рядом. В современном типе игры урон растёт от выдержанного прицела",
      "Die Schrotflinte trifft aus der Nähe stärker und aus der Ferne schwächer, eine Granatenexplosion verletzt auch die Dinosaurier in ihrer Nähe. In der modernen Spielart erhöht ruhiges Zielen den Schaden",
      "La escopeta hace más daño de cerca y menos de lejos, la explosión de una granada también hiere a los dinosaurios cercanos. En el tipo de juego moderno, apuntar con calma aumenta el daño",
      "Le fusil à pompe frappe plus fort de près et moins fort de loin, l'explosion d'une grenade blesse aussi les dinosaures proches. En type de jeu moderne, une visée stable augmente les dégâts",
      "A espingarda causa mais dano de perto e menos de longe, a explosão de uma granada também fere os dinossauros próximos. No tipo de jogo moderno, uma mira firme aumenta o dano",
      "ショットガンは近いほど強く遠いほど弱くなり、グレネードの爆発は近くの恐竜にもダメージを与えます。モダンのゲームタイプでは照準を安定させるとダメージが増えます",
      "霰弹枪近距离伤害更高、远距离更低，榴弹爆炸也会伤及附近的恐龙。在现代游戏类型中，稳定瞄准会提高伤害",
      "Il fucile colpisce più forte da vicino e meno da lontano, l'esplosione di una granata ferisce anche i dinosauri vicini. Nel tipo di gioco Moderno, una mira stabile aumenta i danni",
      "تصيب البندقية بقوة أكبر من قريب وأضعف من بعيد، وانفجار القنبلة يصيب الديناصورات القريبة منه أيضا. في النمط الحديث يزيد التصويب الثابت من الضرر" },
    { "Damage as in the original game: the same at any range, and a grenade hurts only the dinosaur it hits",
      "Урон как в оригинальной игре: одинаковый на любом расстоянии, граната ранит только того динозавра, в которого попала",
      "Schaden wie im Originalspiel: auf jede Entfernung gleich, und eine Granate verletzt nur den Dinosaurier, den sie trifft",
      "Daño como en el juego original: el mismo a cualquier distancia, y una granada solo hiere al dinosaurio al que alcanza",
      "Dégâts comme dans le jeu d'origine : les mêmes à toute distance, et une grenade ne blesse que le dinosaure qu'elle touche",
      "Dano como no jogo original: o mesmo a qualquer distância, e uma granada só fere o dinossauro que atinge",
      "オリジナル版と同じダメージ:距離に関係なく一定で、グレネードは命中した恐竜だけにダメージを与えます",
      "伤害与原版相同：任何距离都一样，榴弹只伤及被击中的恐龙",
      "Danni come nel gioco originale: uguali a qualsiasi distanza, e una granata ferisce solo il dinosauro che colpisce",
      "الضرر كما في اللعبة الأصلية: نفسه على أي مسافة، والقنبلة لا تصيب إلا الديناصور الذي تصطدم به" },
    { "As in the original Resident Evil 4: tank controls with the camera always behind her, she aims standing still and the movement buttons move the aim, back with run turns her around",
      "Как в оригинальной Resident Evil 4: танковое управление и камера всегда за спиной, Регина целится стоя, а кнопки движения ведут прицел; назад с бегом - разворот",
      "Wie im originalen Resident Evil 4: Panzersteuerung mit der Kamera stets hinter ihr, sie zielt im Stehen und die Bewegungstasten führen das Zielen, zurück mit Laufen dreht sie um",
      "Como en el Resident Evil 4 original: control tipo tanque con la cámara siempre detrás, apunta quieta y los botones de movimiento mueven la mira; atrás con correr la hace girar",
      "Comme dans le Resident Evil 4 d'origine : commandes « tank », caméra toujours dans son dos, elle vise à l'arrêt et les touches de déplacement déplacent la visée ; arrière avec course la fait se retourner",
      "Como no Resident Evil 4 original: controle de tanque com a câmera sempre atrás dela, ela mira parada e os botões de movimento movem a mira; para trás com correr a faz dar meia-volta",
      "オリジナル版バイオハザード4と同じ:ラジコン操作でカメラは常に背後、構えると立ち止まり、移動ボタンで狙いを動かします。後ろ+ダッシュで振り向き",
      "与原版《生化危机4》相同：坦克式操作，镜头始终在她身后，举枪时站定，用移动键移动准星；后退加奔跑即可转身",
      "Come nel Resident Evil 4 originale: controlli a carro armato con la telecamera sempre dietro di lei, mira da ferma e i tasti di movimento spostano la mira; indietro più corsa la fa voltare",
      "كما في Resident Evil 4 الأصلية: تحكم الدبابة والكاميرا خلفها دائما، تصوب وهي واقفة وأزرار الحركة تحرك التصويب، والخلف مع الركض يديرها للخلف" },
    { "Run with Left Stick", "Бег левым стиком", "Laufen mit linkem Stick", "Correr con el stick izquierdo",
      "Course au stick gauche", "Correr com o analógico esquerdo", "左スティックでダッシュ", "左摇杆奔跑",
      "Corsa con lo stick sinistro", "الركض بالعصا اليسرى" },
    { "Clicking the left stick (L3): Toggle - Regina runs until she stops or raises the weapon; Hold - only while it is held down",
      "Нажатие левого стика (L3): Переключение - Регина бежит, пока не остановится или не поднимет оружие; Удержание - только пока стик нажат",
      "Klick auf den linken Stick (L3): Umschalten - Regina läuft, bis sie stehen bleibt oder die Waffe hebt; Halten - nur solange er gedrückt ist",
      "Pulsar el stick izquierdo (L3): Alternar - Regina corre hasta que se detiene o alza el arma; Mantener - solo mientras lo mantienes pulsado",
      "Clic du stick gauche (L3) : Bascule - Regina court jusqu'à s'arrêter ou lever son arme ; Maintien - seulement tant qu'il est enfoncé",
      "Clique do analógico esquerdo (L3): Alternar - Regina corre até parar ou erguer a arma; Segurar - só enquanto estiver pressionado",
      "左スティック押し込み(L3):切り替え - 止まるか武器を構えるまで走り続けます。長押し - 押している間だけ走ります",
      "按下左摇杆(L3)：切换 - 瑞吉娜持续奔跑，直到停下或举起武器；按住 - 仅在按住时奔跑",
      "Premendo lo stick sinistro (L3): Alterna - Regina corre finché non si ferma o alza l'arma; Tieni premuto - solo finché lo tieni premuto",
      "الضغط على العصا اليسرى (L3): تبديل - تركض ريجينا حتى تتوقف أو ترفع السلاح؛ ضغط مستمر - فقط ما دامت مضغوطة" },
    { "Mouse Look", "Обзор мышью", "Kamera per Maus", "Cámara con el ratón", "Caméra à la souris",
      "Câmera com o mouse", "マウスで視点操作", "鼠标视角", "Visuale col mouse", "النظر بالماوس" },
    { "Only in the Modern game type. On: the mouse turns the camera and the cursor is hidden while you play. Off: the cursor stays free - handy when playing with a gamepad",
      "Только в современном типе игры. Вкл - мышь поворачивает камеру, курсор во время игры скрыт. Выкл - курсор свободен: удобно, если играете на геймпаде",
      "Nur in der modernen Spielart. An: Die Maus dreht die Kamera, der Mauszeiger ist beim Spielen ausgeblendet. Aus: Der Mauszeiger bleibt frei - praktisch beim Spielen mit Gamepad",
      "Solo en el tipo de juego moderno. Sí: el ratón gira la cámara y el cursor se oculta durante la partida. No: el cursor queda libre, útil si juegas con mando",
      "Uniquement en type de jeu moderne. Oui : la souris tourne la caméra et le curseur est masqué pendant la partie. Non : le curseur reste libre, pratique pour jouer à la manette",
      "Só no tipo de jogo moderno. Sim: o mouse gira a câmera e o cursor fica oculto durante o jogo. Não: o cursor fica livre, útil ao jogar com controle",
      "モダンタイプのみ。オン:マウスでカメラを回し、プレイ中はカーソルを隠します。オフ:カーソルは自由なまま。ゲームパッドで遊ぶときに便利です",
      "仅限现代类型。开：用鼠标转动镜头，游戏时隐藏光标。关：光标保持自由，适合用手柄游玩",
      "Solo nel tipo Moderno. Sì: il mouse ruota la telecamera e il cursore è nascosto mentre giochi. No: il cursore resta libero, comodo se giochi con un controller",
      "في النمط الحديث فقط. تشغيل: يدير الماوس الكاميرا ويختفي المؤشر أثناء اللعب. إيقاف: يبقى المؤشر حرا - مفيد عند اللعب بوحدة التحكم" },
    { "Stick Dead Zone", "Мёртвая зона стика", "Stick-Totzone", "Zona muerta del stick", "Zone morte du stick",
      "Zona morta do analógico", "スティックのデッドゾーン", "摇杆死区", "Zona morta dello stick", "المنطقة الميتة للعصا" },
    { "How far to tilt the right stick before the camera starts to move",
      "Насколько отклонить правый стик, прежде чем камера начнёт поворачиваться",
      "Wie weit der rechte Stick geneigt werden muss, bevor sich die Kamera dreht",
      "Cuánto inclinar el stick derecho antes de que la cámara empiece a girar",
      "Inclinaison du stick droit nécessaire avant que la caméra ne commence à tourner",
      "Quanto inclinar o analógico direito antes de a câmera começar a girar",
      "カメラが回り始めるまでに右スティックを倒す量", "镜头开始转动前右摇杆需推动的幅度",
      "Quanto inclinare lo stick destro prima che la telecamera inizi a muoversi",
      "مقدار إمالة العصا اليمنى قبل أن تبدأ الكاميرا بالحركة" },
    /* 15.09 вечер: «Cutscene Skip» убран из меню (пропуск всегда включён); «Door Transitions»
     * стал «Door Transitions Skip» (Вкл = пропуск) */
    { "Door Transitions Skip", "Пропуск сцен дверей", "Türsequenzen überspringen", "Omitir transiciones de puertas",
      "Passer les transitions des portes", "Pular transições de portas", "ドア演出スキップ", "跳过开门过场",
      "Salta transizioni delle porte", "تخطي مشاهد الأبواب" },
    { "On: the next room loads right away. Off: the door-opening scenes play as in the original",
      "Вкл - следующая комната загружается сразу. Выкл - сцены открытия дверей идут, как в оригинале",
      "An: Der nächste Raum lädt sofort. Aus: Die Türöffnungsszenen laufen wie im Original",
      "Sí: la siguiente sala carga al instante. No: las escenas de puertas se reproducen como en el original",
      "Oui : la pièce suivante se charge aussitôt. Non : les scènes d'ouverture de porte se jouent comme dans l'original",
      "Sim: a próxima sala carrega na hora. Não: as cenas de abrir portas são exibidas como no original",
      "オン:次の部屋をすぐ読み込みます。オフ:オリジナルと同じくドアを開ける演出を再生します",
      "开：立即载入下一个房间。关：像原版一样播放开门过场",
      "Sì: la stanza successiva si carica subito. No: le scene delle porte vengono riprodotte come nell'originale",
      "تشغيل: تحمل الغرفة التالية فورا. إيقاف: تعرض مشاهد فتح الأبواب كما في الأصل" },
    /* 16.11: затемнение при пропуске двери */
    { "Door Skip Fade", "Пропуск с затемнением", "Überspringen mit Abblende", "Omitir con fundido", "Passer avec fondu",
      "Pular com escurecimento", "スキップ時の暗転", "跳过时淡入淡出", "Salta con dissolvenza", "التخطي مع التعتيم" },
    { "With Door Transitions Skip on. On: the screen fades to black and the next room fades in, as in the original. Off: the next room appears at once",
      "При пропуске сцен дверей. Вкл - экран темнеет, следующая комната проявляется из темноты, как в оригинале. Выкл - следующая комната появляется сразу",
      "Bei übersprungenen Türsequenzen. An: Das Bild blendet ab und der nächste Raum blendet auf, wie im Original. Aus: Der nächste Raum erscheint sofort",
      "Con las transiciones de puertas omitidas. Sí: la pantalla se funde a negro y la siguiente sala aparece con un fundido, como en el original. No: la siguiente sala aparece al instante",
      "Avec les transitions des portes passées. Oui : l'écran passe au noir et la pièce suivante apparaît en fondu, comme dans l'original. Non : la pièce suivante apparaît aussitôt",
      "Com as transições de portas puladas. Sim: a tela escurece e a próxima sala surge do escuro, como no original. Não: a próxima sala aparece na hora",
      "ドア演出スキップがオンのとき。オン:オリジナルと同じく画面が暗転し、次の部屋がフェードインします。オフ:次の部屋がすぐに表示されます",
      "开启跳过开门过场时。开：像原版一样画面渐暗，下一个房间渐显。关：下一个房间立即出现",
      "Con le transizioni delle porte saltate. Sì: lo schermo sfuma al nero e la stanza successiva appare in dissolvenza, come nell'originale. No: la stanza successiva appare subito",
      "عند تخطي مشاهد الأبواب. تشغيل: تظلم الشاشة ثم تظهر الغرفة التالية تدريجيا، كما في الأصل. إيقاف: تظهر الغرفة التالية فورا" },
    /* 07.12: пропуск двери нажатием кнопки пропуска (Door Skip Button) */
    { "Door Skip Button", "Пропуск дверей кнопкой", "Tür per Taste überspringen", "Omitir puertas con botón",
      "Passer les portes par touche", "Pular portas com botão", "ボタンでドア演出スキップ", "按键跳过开门过场",
      "Salta porte con tasto", "تخطي الأبواب بزر" },
    { "With Door Transitions Skip off. On: during a door-opening scene, press Space or Pause (Start on a gamepad) and the next room loads right away. Off: the scene plays to the end",
      "При выключенном пропуске сцен дверей. Вкл - во время сцены открытия двери нажми Пробел или паузу (Start на геймпаде), и следующая комната загрузится сразу. Выкл - сцена идёт до конца",
      "Bei abgeschaltetem Überspringen der Türsequenzen. An: Während einer Türöffnungsszene Leertaste oder Pause drücken (Start am Gamepad), und der nächste Raum lädt sofort. Aus: Die Szene läuft bis zum Ende",
      "Con las transiciones de puertas sin omitir. Sí: durante una escena de puerta, pulsa Espacio o Pausa (Start en el mando) y la siguiente sala carga al instante. No: la escena se reproduce hasta el final",
      "Avec les transitions des portes non passées. Oui : pendant une scène d'ouverture de porte, appuyez sur Espace ou Pause (Start sur la manette) et la pièce suivante se charge aussitôt. Non : la scène se joue jusqu'au bout",
      "Com as transições de portas sem pular. Sim: durante uma cena de abrir porta, aperte Espaço ou Pausa (Start no controle) e a próxima sala carrega na hora. Não: a cena é exibida até o fim",
      "ドア演出スキップがオフのとき。オン:ドアを開ける演出中にスペースかポーズ(ゲームパッドはStart)を押すと、次の部屋をすぐ読み込みます。オフ:演出を最後まで再生します",
      "关闭跳过开门过场时。开：开门过场中按空格或暂停键（手柄为Start），立即载入下一个房间。关：过场播放到结束",
      "Con le transizioni delle porte non saltate. Sì: durante una scena di apertura porta, premi Spazio o Pausa (Start sul controller) e la stanza successiva si carica subito. No: la scena viene riprodotta fino alla fine",
      "عند إيقاف تخطي مشاهد الأبواب. تشغيل: أثناء مشهد فتح الباب اضغط المسافة أو الإيقاف المؤقت (Start في يد التحكم) فتحمل الغرفة التالية فورا. إيقاف: يعرض المشهد حتى نهايته" },
    { "Crosshair", "Прицел", "Fadenkreuz", "Retícula", "Réticule", "Mira", "照準", "准星", "Mirino", "علامة التصويب" },
    /* 23.09: вид предметов (вкладка GAME) */
    { "Item View", "Вид предметов", "Gegenstände", "Vista de objetos", "Affichage des objets", "Exibição de itens",
      "アイテム表示", "道具显示", "Vista degli oggetti", "عرض الأغراض" },
    { "Modern: pickups lie still on the floor. Original: they spin and sit where the original game puts them",
      "Современный - предметы лежат неподвижно на полу. Оригинальный - крутятся и стоят там, где их ставит оригинальная игра",
      "Modern: Gegenstände liegen ruhig auf dem Boden. Original: Sie drehen sich und stehen dort, wo das Originalspiel sie platziert",
      "Moderno: los objetos quedan quietos en el suelo. Original: giran y se colocan donde los pone el juego original",
      "Moderne : les objets restent immobiles au sol. Original : ils tournent et se placent comme dans le jeu d'origine",
      "Moderno: os itens ficam parados no chão. Original: giram e ficam onde o jogo original os coloca",
      "モダン:アイテムは床に静止して置かれます。オリジナル:オリジナル版と同じく回転し、元の位置に置かれます",
      "现代：道具静止地放在地面上。原版：像原版游戏一样旋转并放在原来的位置",
      "Moderno: gli oggetti restano fermi sul pavimento. Originale: ruotano e stanno dove li mette il gioco originale",
      "حديث: تبقى الأغراض ساكنة على الأرض. أصلي: تدور وتوجد حيث تضعها اللعبة الأصلية" },
    /* 12.10: подсветка предметов (вкладка GAME) */
    { "Item Highlight", "Подсветка предметов", "Gegenstände hervorheben", "Resaltar objetos", "Surbrillance des objets",
      "Destacar itens", "アイテムの光", "道具高亮", "Evidenzia oggetti", "إبراز الأغراض" },
    { "Every few seconds a light sweeps over the items you can pick up, so they are easier to find. Off: items look as in the original game",
      "Раз в несколько секунд по предметам, которые можно подобрать, пробегает блик - их легче заметить. Выкл - предметы как в оригинальной игре",
      "Alle paar Sekunden gleitet ein Lichtschimmer über Gegenstände, die man aufheben kann - so findet man sie leichter. Aus: Gegenstände wie im Originalspiel",
      "Cada pocos segundos un destello recorre los objetos que se pueden recoger, para encontrarlos con facilidad. No: objetos como en el juego original",
      "Toutes les quelques secondes, un reflet balaie les objets à ramasser pour qu'on les repère plus facilement. Non : objets comme dans le jeu d'origine",
      "A cada poucos segundos um brilho passa pelos itens que podem ser pegos, para encontrá-los com facilidade. Não: itens como no jogo original",
      "数秒ごとに拾えるアイテムの上を光が走り、見つけやすくなります。オフ:オリジナル版と同じ見た目",
      "每隔几秒，可拾取的道具上会掠过一道光，更容易发现。关：道具与原版游戏相同",
      "Ogni pochi secondi un bagliore passa sugli oggetti raccoglibili, così si trovano più facilmente. No: oggetti come nel gioco originale",
      "كل بضع ثوان يمر ضوء على الأغراض التي يمكنك التقاطها ليسهل العثور عليها. إيقاف: تبدو الأغراض كما في اللعبة الأصلية" },
    /* 13.10.2026 ночь: GAME -> Aim Walk (ходьба в прицеле) - пояснения режимов 1..5 (ch_aim_walk_hint, main.cpp) */
    { "Aim Walk",
      "Ходьба в прицеле",
      "Gehen beim Zielen",
      "Caminar apuntando",
      "Marche en visant",
      "Andar mirando",
      "構えたまま移動",
      "瞄准时移动", "Camminata in mira", "المشي أثناء التصويب" },
    { "Regina turns to face where she walks, the weapon raised",
      "Регина поворачивается туда, куда идёт, с поднятым оружием",
      "Regina dreht sich in Laufrichtung, die Waffe bleibt erhoben",
      "Regina se gira hacia donde camina, con el arma en alto",
      "Regina se tourne vers là où elle marche, arme levée",
      "Regina se vira para onde anda, com a arma erguida",
      "レジーナは武器を構えたまま、歩く方向へ向きを変えます",
      "瑞吉娜举着武器，转身朝行走方向前进", "Regina si gira verso dove cammina, con l'arma alzata",
      "تستدير ريجينا نحو اتجاه مشيها والسلاح مرفوع" },
    { "Strafe: she keeps aiming at the crosshair and steps in any direction",
      "Стрейф: она целится в перекрестие и шагает в любую сторону",
      "Seitwärtsgehen: Sie zielt weiter aufs Fadenkreuz und geht in jede Richtung",
      "Desplazamiento lateral: sigue apuntando a la mira y se mueve en cualquier dirección",
      "Pas latéraux : elle vise toujours le réticule et se déplace dans toutes les directions",
      "Movimento lateral: ela continua mirando na mira e anda em qualquer direção",
      "ストレイフ：照準を狙ったまま、どの方向にも歩きます",
      "横移：始终瞄准准星，可向任意方向移动", "Spostamento laterale: continua a mirare al mirino e si muove in qualsiasi direzione",
      "مشي جانبي: تبقى مصوبة نحو علامة التصويب وتخطو في أي اتجاه" },
    { "Strafe, and on a side step the body turns a little toward it",
      "Стрейф, а при шаге вбок корпус немного поворачивается к шагу",
      "Seitwärtsgehen, bei einem Schritt zur Seite dreht sich der Körper etwas mit",
      "Desplazamiento lateral; al dar un paso al lado, el cuerpo gira un poco hacia él",
      "Pas latéraux ; sur un pas de côté, le corps se tourne un peu vers lui",
      "Movimento lateral; ao dar um passo para o lado, o corpo gira um pouco para ele",
      "ストレイフ。横に歩くと体が少しその方向へ向きます",
      "横移；向侧面迈步时身体会稍微转向该侧", "Spostamento laterale; con un passo di lato il corpo si gira un po' verso di esso",
      "مشي جانبي، ومع الخطوة الجانبية يستدير الجسم قليلا نحوها" },
    { "Strafe with the body turned to the step",
      "Стрейф: корпус поворачивается к шагу",
      "Seitwärtsgehen mit dem Körper zur Schrittrichtung",
      "Desplazamiento lateral con el cuerpo hacia el paso",
      "Pas latéraux, le corps tourné vers le pas",
      "Movimento lateral com o corpo virado para o passo",
      "ストレイフ。体が歩く方向へ向きます",
      "横移：身体转向迈步方向", "Spostamento laterale con il corpo girato verso il passo", "مشي جانبي والجسم مستدير نحو الخطوة" },
    { "As 4, and while walking the camera is the usual one, not the aiming one",
      "Как 4, а на ходу камера обычная, как без прицела",
      "Wie 4, beim Gehen ist die Kamera die normale, nicht die Zielkamera",
      "Como 4, y al caminar la cámara es la normal, no la de apuntar",
      "Comme 4, et en marchant la caméra est la normale, pas celle de visée",
      "Como 4, e ao andar a câmera é a normal, não a de mira",
      "4と同じですが、歩行中は構えていない時と同じ通常のカメラです",
      "同4，但行走时使用普通镜头，而非瞄准镜头", "Come 4, e camminando la telecamera è quella normale, non quella di mira",
      "مثل 4، وأثناء المشي تكون الكاميرا العادية لا كاميرا التصويب" },
    { "Crosshair While Walking",
      "Перекрестие на ходу",
      "Fadenkreuz beim Gehen",
      "Retícula al caminar",
      "Réticule en marchant",
      "Mira ao andar",
      "移動中の照準",
      "移动时的准星", "Mirino in movimento", "علامة التصويب أثناء المشي" },
    { "On: the crosshair stays on the screen while Regina walks with the weapon raised. Off: it is hidden while she walks and comes back when she stops",
      "Вкл - перекрестие видно и когда Регина идёт с поднятым оружием. Выкл - на ходу оно скрыто и возвращается, как только она остановится",
      "An: Das Fadenkreuz bleibt sichtbar, während Regina mit erhobener Waffe geht. Aus: Beim Gehen ist es ausgeblendet und kehrt zurück, sobald sie stehen bleibt",
      "Sí: la retícula sigue en pantalla mientras Regina camina con el arma en alto. No: se oculta al caminar y vuelve en cuanto se detiene",
      "Oui : le réticule reste à l'écran pendant que Regina marche arme levée. Non : il disparaît pendant la marche et revient dès qu'elle s'arrête",
      "Sim: a mira continua na tela enquanto Regina anda com a arma erguida. Não: ela some ao andar e volta assim que Regina para",
      "オン:武器を構えて歩いている間も照準を表示します。オフ:歩いている間は隠れ、止まると戻ります",
      "开：瑞吉娜举枪行走时准星仍显示在屏幕上。关：行走时隐藏，停下后重新出现",
      "Sì: il mirino resta sullo schermo mentre Regina cammina con l'arma alzata. No: si nasconde mentre cammina e torna quando si ferma",
      "تشغيل: تبقى علامة التصويب على الشاشة أثناء مشي ريجينا والسلاح مرفوع. إيقاف: تختفي أثناء المشي وتعود عندما تتوقف" },
    /* 27.09: анимация лиц (вкладка GAME) */
    { "Face Animation", "Анимация лиц", "Gesichtsanimation", "Animación facial", "Animation des visages", "Animação facial",
      "顔のアニメーション", "面部动画", "Animazione facciale", "تحريك الوجوه" },
    { "On: characters blink, look around, move their lips to the voice and show emotions in dialogue. Off: faces stay as in the original game",
      "Вкл - персонажи моргают, смотрят по сторонам, двигают губами под голос и показывают эмоции в диалогах. Выкл - лица как в оригинале",
      "An: Figuren blinzeln, schauen umher, bewegen die Lippen zur Stimme und zeigen Gefühle in Dialogen. Aus: Gesichter wie im Original",
      "Sí: los personajes parpadean, miran alrededor, mueven los labios con la voz y muestran emociones en los diálogos. No: caras como en el original",
      "Oui : les personnages clignent des yeux, regardent autour d'eux, bougent les lèvres avec la voix et montrent leurs émotions. Non : visages comme dans l'original",
      "Sim: os personagens piscam, olham ao redor, mexem os lábios com a voz e mostram emoções nos diálogos. Não: rostos como no original",
      "オン:会話中にキャラクターがまばたきし、視線を動かし、声に合わせて口を動かし、感情を表します。オフ:オリジナルと同じ顔",
      "开：对话时角色会眨眼、环顾四周、随语音动嘴并表现情绪。关：面部与原版相同",
      "Sì: i personaggi sbattono le palpebre, si guardano intorno, muovono le labbra con la voce e mostrano emozioni nei dialoghi. No: volti come nel gioco originale",
      "تشغيل: ترمش الشخصيات وتتلفت وتحرك شفاهها مع الصوت وتظهر المشاعر في الحوار. إيقاف: تبقى الوجوه كما في اللعبة الأصلية" },
    /* 04.11.2026 (GitHub #20): карта инвентаря (вкладка GAME) */
    { "Map Marker", "Метка на карте", "Kartenmarkierung", "Marcador en el mapa", "Repère sur la carte", "Marcador no mapa",
      "マップのマーカー", "地图标记", "Indicatore sulla mappa", "علامة على الخريطة" },
    { "On: an arrow on the map shows where Regina stands and where she faces. Off: only her room is coloured, as in the original game",
      "Вкл - стрелка на карте показывает, где стоит Регина и куда она смотрит. Выкл - закрашена только её комната, как в оригинале",
      "An: Ein Pfeil auf der Karte zeigt, wo Regina steht und wohin sie schaut. Aus: nur ihr Raum ist eingefärbt, wie im Original",
      "Sí: una flecha en el mapa muestra dónde está Regina y hacia dónde mira. No: solo se colorea su sala, como en el original",
      "Oui : une flèche sur la carte montre où se trouve Regina et où elle regarde. Non : seule sa salle est colorée, comme dans l'original",
      "Sim: uma seta no mapa mostra onde Regina está e para onde olha. Não: só a sala dela fica colorida, como no original",
      "オン:マップ上の矢印がレジーナの位置と向きを示します。オフ:オリジナルと同じく、いる部屋だけに色が付きます",
      "开：地图上的箭头显示瑞吉娜所在的位置和朝向。关：只给她所在的房间上色，与原版相同",
      "Sì: una freccia sulla mappa mostra dove si trova Regina e dove guarda. No: è colorata solo la sua stanza, come nel gioco originale",
      "تشغيل: يبيّن سهم على الخريطة مكان ريجينا والاتجاه الذي تنظر إليه. إيقاف: تُلوَّن غرفتها فقط كما في اللعبة الأصلية" },
    { "Map Room Names", "Имена комнат на карте", "Raumnamen auf der Karte", "Nombres de salas en el mapa", "Noms des salles sur la carte",
      "Nomes das salas no mapa", "マップの部屋名", "地图房间名称", "Nomi delle stanze sulla mappa", "أسماء الغرف على الخريطة" },
    { "On: point at a room on the map with the mouse or the right stick to light it up and see its name. Off: as in the original game",
      "Вкл - наведите мышь или правый стик на комнату на карте: она подсветится и покажет своё название. Выкл - как в оригинале",
      "An: Mit der Maus oder dem rechten Stick auf einen Raum der Karte zeigen - er leuchtet auf und zeigt seinen Namen. Aus: wie im Original",
      "Sí: apunta a una sala del mapa con el ratón o el stick derecho para resaltarla y ver su nombre. No: como en el original",
      "Oui : pointez une salle de la carte avec la souris ou le stick droit pour l'éclairer et voir son nom. Non : comme dans l'original",
      "Sim: aponte para uma sala do mapa com o mouse ou o analógico direito para destacá-la e ver o nome. Não: como no original",
      "オン:マウスか右スティックでマップの部屋を指すと、部屋が光って名前が表示されます。オフ:オリジナルと同じ",
      "开：用鼠标或右摇杆指向地图上的房间，房间会高亮并显示名称。关：与原版相同",
      "Sì: punta una stanza della mappa con il mouse o lo stick destro per illuminarla e vederne il nome. No: come nel gioco originale",
      "تشغيل: أشِر إلى غرفة على الخريطة بالفأرة أو العصا اليمنى لتضيء ويظهر اسمها. إيقاف: كما في اللعبة الأصلية" },
    /* 04.11.2026 (GitHub #19): быстрые слоты (вкладка GAME, заголовок раздела в Controls) */
    { "Quick Slots", "Быстрые слоты", "Schnellslots", "Ranuras rápidas", "Emplacements rapides", "Slots rápidos",
      "クイックスロット", "快捷栏", "Slot rapidi", "الخانات السريعة" },
    { "On: weapons, ammo and reloading on buttons, without the inventory. Off: as in the original game",
      "Вкл - оружие, патроны и перезарядка на кнопках, без инвентаря. Выкл - как в оригинале",
      "An: Waffen, Munition und Nachladen per Taste, ohne Inventar. Aus: wie im Original",
      "Sí: armas, munición y recarga con botones, sin el inventario. No: como en el original",
      "Oui : armes, munitions et rechargement sur des boutons, sans l'inventaire. Non : comme dans l'original",
      "Sim: armas, munição e recarga em botões, sem o inventário. Não: como no original",
      "オン:インベントリを開かずに、ボタンで武器、弾薬、リロード。オフ:オリジナルと同じ",
      "开：无需打开物品栏，用按键切换武器和弹药、装填。关：与原版相同",
      "Sì: armi, munizioni e ricarica sui tasti, senza l'inventario. No: come nel gioco originale",
      "تشغيل: الأسلحة والذخيرة وإعادة التلقيم بالأزرار دون فتح المخزون. إيقاف: كما في اللعبة الأصلية" },
    /* 04.11.2026 (GitHub #18): скорость инвентаря (вкладка GAME) */
    { "Inventory Speed", "Скорость инвентаря", "Inventartempo", "Velocidad del inventario", "Vitesse de l'inventaire",
      "Velocidade do inventário", "インベントリの速度", "物品栏速度", "Velocità dell'inventario", "سرعة المخزون" },
    { "The inventory and its texts run two or three times faster. Music, sounds and scrolling with a held button keep their usual pace",
      "Инвентарь и его тексты идут в два или три раза быстрее. Музыка, звуки и прокрутка с зажатой кнопкой - в обычном темпе",
      "Das Inventar und seine Texte laufen zwei- oder dreimal so schnell. Musik, Geräusche und Blättern mit gehaltener Taste bleiben im normalen Tempo",
      "El inventario y sus textos van dos o tres veces más rápido. La música, los sonidos y el desplazamiento con un botón pulsado mantienen su ritmo",
      "L'inventaire et ses textes vont deux ou trois fois plus vite. La musique, les sons et le défilement bouton maintenu gardent leur rythme",
      "O inventário e seus textos ficam duas ou três vezes mais rápidos. Música, sons e rolagem com um botão pressionado mantêm o ritmo normal",
      "インベントリとその文章が2倍または3倍の速さで進みます。音楽、効果音、ボタン長押しのスクロールは通常の速さのままです",
      "物品栏及其文字以两倍或三倍速度运行。音乐、音效和按住按键时的滚动保持正常速度",
      "L'inventario e i suoi testi vanno due o tre volte più veloci. Musica, suoni e scorrimento con un tasto premuto mantengono il ritmo normale",
      "يعمل المخزون ونصوصه أسرع بمرتين أو ثلاث. تبقى الموسيقى والأصوات والتمرير مع ضغط زر مستمر بسرعتها المعتادة" },
    { "Shape of the aim marker: each weapon has its own, or one fixed shape",
      "Вид отметки прицела: своя у каждого оружия или одна на всё",
      "Form der Zielmarkierung: je Waffe eigene oder eine feste Form",
      "Forma de la marca de apuntado: una por arma o una fija",
      "Forme du repère de visée : propre à chaque arme ou unique",
      "Formato da marca de mira: um por arma ou um fixo",
      "照準マークの形:武器ごと、または固定", "瞄准标记的形状：每种武器各一种或统一形状",
      "Forma del segno di mira: ogni arma ha la sua, oppure una forma fissa",
      "شكل علامة التصويب: لكل سلاح شكله، أو شكل واحد ثابت" },
    /* 25.09 ночь: вкладка GRAPHICS — тени, материалы, сглаживание, затенение */
    { "GRAPHICS", "ГРАФИКА", "GRAFIK", "GRÁFICOS", "GRAPHISMES", "GRÁFICOS", "グラフィック", "图形", "GRAFICA", "الرسومات" },
    { "Shadows", "Тени", "Schatten", "Sombras", "Ombres", "Sombras", "影", "阴影", "Ombre", "الظلال" },
    { "Soft shadows from the room's lamps under Regina and the creatures. Off: the round shadow spots of the original game",
      "Мягкие тени от ламп комнаты под Региной и существами. Выкл - круглые пятна-тени оригинальной игры",
      "Weiche Schatten der Raumlampen unter Regina und den Kreaturen. Aus: die runden Schattenflecken des Originalspiels",
      "Sombras suaves de las lámparas de la sala bajo Regina y las criaturas. No: las manchas de sombra redondas del juego original",
      "Ombres douces des lampes de la pièce sous Regina et les créatures. Non : les taches d'ombre rondes du jeu d'origine",
      "Sombras suaves das lâmpadas da sala sob Regina e as criaturas. Não: as manchas de sombra redondas do jogo original",
      "部屋のライトによるレジーナやクリーチャーの柔らかい影。オフ:オリジナル版の丸い影",
      "房间灯光在瑞吉娜和生物身下投出的柔和阴影。关：原版游戏的圆形阴影",
      "Ombre morbide delle lampade della stanza sotto Regina e le creature. No: le macchie d'ombra rotonde del gioco originale",
      "ظلال ناعمة من مصابيح الغرفة تحت ريجينا والمخلوقات. إيقاف: بقع الظل المستديرة في اللعبة الأصلية" },
    { "Materials", "Материалы", "Materialien", "Materiales", "Matériaux", "Materiais", "マテリアル", "材质", "Materiali",
      "المواد" },
    { "Reflections on floors, highlights on metal and tile, glowing screens and lamps with their light. Off: surfaces look as in the original game",
      "Отражения на полу, блики на металле и кафеле, светящиеся экраны и лампы с их светом. Выкл - поверхности как в оригинальной игре",
      "Spiegelungen auf Böden, Glanzlichter auf Metall und Fliesen, leuchtende Bildschirme und Lampen mit ihrem Licht. Aus: Oberflächen wie im Originalspiel",
      "Reflejos en el suelo, brillos en metal y azulejos, pantallas y lámparas que brillan con su luz. No: superficies como en el juego original",
      "Reflets sur le sol, éclats sur le métal et le carrelage, écrans et lampes lumineux avec leur lumière. Non : surfaces comme dans le jeu d'origine",
      "Reflexos no chão, brilhos em metal e azulejos, telas e lâmpadas que brilham com sua luz. Não: superfícies como no jogo original",
      "床の反射、金属やタイルのハイライト、光る画面やライトとその光。オフ:オリジナル版と同じ見た目",
      "地面反射、金属和瓷砖上的高光、发光的屏幕和灯及其光照。关：表面与原版游戏相同",
      "Riflessi sui pavimenti, lucentezza su metallo e piastrelle, schermi e lampade luminosi con la loro luce. No: superfici come nel gioco originale",
      "انعكاسات على الأرضيات، ولمعان على المعدن والبلاط، وشاشات ومصابيح متوهجة بضوئها. إيقاف: تبدو الأسطح كما في اللعبة الأصلية" },
    { "Anti-Aliasing", "Сглаживание", "Kantenglättung", "Antialiasing", "Anticrénelage", "Anti-aliasing", "アンチエイリアス", "抗锯齿",
      "Anti-aliasing", "تنعيم الحواف" },
    /* 25.10.2026: + FXAA / SMAA / CMAA2 в меню сглаживания */
    { "Smooths jagged edges. MSAA is the cleanest and takes the most video card time; FXAA, SMAA and CMAA2 are lighter filters of the finished picture",
      "Сглаживает ступенчатые края. MSAA - самое чистое и больше всего нагружает видеокарту; FXAA, SMAA и CMAA2 - лёгкие фильтры готовой картинки",
      "Glättet gezackte Kanten. MSAA ist am saubersten und kostet die meiste Grafikkarten-Leistung; FXAA, SMAA und CMAA2 sind leichtere Filter des fertigen Bildes",
      "Suaviza los bordes dentados. MSAA es el más limpio y el que más exige a la tarjeta gráfica; FXAA, SMAA y CMAA2 son filtros más ligeros sobre la imagen final",
      "Adoucit les bords crénelés. Le MSAA est le plus net et sollicite le plus la carte graphique ; FXAA, SMAA et CMAA2 sont des filtres plus légers appliqués à l'image finale",
      "Suaviza as bordas serrilhadas. O MSAA é o mais limpo e o que mais exige da placa de vídeo; FXAA, SMAA e CMAA2 são filtros mais leves sobre a imagem final",
      "ギザギザの縁をなめらかにします。MSAAは最もきれいですがビデオカードの負荷が最も大きく、FXAA・SMAA・CMAA2は完成した画像にかける軽いフィルターです",
      "平滑锯齿边缘。MSAA 效果最干净，显卡负担也最大；FXAA、SMAA 和 CMAA2 是作用于最终画面的较轻滤镜",
      "Smussa i bordi seghettati. L'MSAA è il più pulito e impegna di più la scheda video; FXAA, SMAA e CMAA2 sono filtri più leggeri sull'immagine finale",
      "ينعم الحواف المسننة. MSAA هو الأنقى ويأخذ أكثر وقت من بطاقة الرسومات؛ FXAA وSMAA وCMAA2 مرشحات أخف للصورة النهائية" },
    /* значения сглаживания - названия технологий, во всех языках одинаковые */
    { "MSAA 2x", "MSAA 2x", "MSAA 2x", "MSAA 2x", "MSAA 2x", "MSAA 2x", "MSAA 2x", "MSAA 2x", "MSAA 2x", "MSAA 2x" },
    { "MSAA 4x", "MSAA 4x", "MSAA 4x", "MSAA 4x", "MSAA 4x", "MSAA 4x", "MSAA 4x", "MSAA 4x", "MSAA 4x", "MSAA 4x" },
    { "MSAA 8x", "MSAA 8x", "MSAA 8x", "MSAA 8x", "MSAA 8x", "MSAA 8x", "MSAA 8x", "MSAA 8x", "MSAA 8x", "MSAA 8x" },
    { "FXAA", "FXAA", "FXAA", "FXAA", "FXAA", "FXAA", "FXAA", "FXAA", "FXAA", "FXAA" },
    { "SMAA", "SMAA", "SMAA", "SMAA", "SMAA", "SMAA", "SMAA", "SMAA", "SMAA", "SMAA" },
    { "CMAA2", "CMAA2", "CMAA2", "CMAA2", "CMAA2", "CMAA2", "CMAA2", "CMAA2", "CMAA2", "CMAA2" },
    { "Ambient Occlusion", "Затенение", "Umgebungsverdeckung", "Oclusión ambiental", "Occlusion ambiante", "Oclusão de ambiente",
      "アンビエントオクルージョン", "环境光遮蔽", "Occlusione ambientale", "الإطباق المحيطي" },
    { "Soft shading in corners and where objects meet the floor (SSAO): low, medium or high strength",
      "Мягкое затенение в углах и там, где предметы касаются пола (SSAO): слабое, среднее или сильное",
      "Weiche Schattierung in Ecken und dort, wo Gegenstände den Boden berühren (SSAO): niedrig, mittel oder hoch",
      "Sombreado suave en las esquinas y donde los objetos tocan el suelo (SSAO): bajo, medio o alto",
      "Ombrage doux dans les coins et là où les objets touchent le sol (SSAO) : faible, moyen ou élevé",
      "Sombreamento suave nos cantos e onde os objetos tocam o chão (SSAO): baixo, médio ou alto",
      "隅や物が床に接する部分の柔らかい陰影(SSAO):弱・中・強",
      "角落和物体接触地面处的柔和阴影（SSAO）：弱、中或强",
      "Ombreggiatura morbida negli angoli e dove gli oggetti toccano il pavimento (SSAO): intensità bassa, media o alta",
      "تظليل ناعم في الزوايا وحيث تلامس الأجسام الأرض (SSAO): بقوة منخفضة أو متوسطة أو عالية" },
    /* 27.09: дымка у ламп (вкладка GRAPHICS) */
    { "Lamp Haze", "Дымка у ламп", "Lampendunst", "Neblina de luces", "Brume lumineuse", "Névoa das luzes",
      "ランプのもや", "灯光雾气", "Foschia delle luci", "ضباب المصابيح" },
    { "A light haze in the air around lamps and glowing panels. Off: clear air, as in the original game",
      "Лёгкая дымка в воздухе у ламп и светящихся панелей. Выкл - чистый воздух, как в оригинале",
      "Leichter Dunst in der Luft um Lampen und leuchtende Paneele. Aus: klare Luft wie im Originalspiel",
      "Una ligera neblina en el aire alrededor de las lámparas y los paneles luminosos. No: aire limpio, como en el juego original",
      "Une légère brume dans l'air autour des lampes et des panneaux lumineux. Non : air clair, comme dans le jeu original",
      "Uma leve névoa no ar ao redor das lâmpadas e dos painéis luminosos. Não: ar limpo, como no jogo original",
      "ランプや光るパネルの周りの空気にかすかなもやがかかります。オフ:オリジナルと同じ澄んだ空気",
      "灯光和发光面板周围的空气中有淡淡的雾气。关：空气清澈，与原版游戏相同",
      "Una leggera foschia nell'aria intorno alle lampade e ai pannelli luminosi. No: aria limpida, come nel gioco originale",
      "ضباب خفيف في الهواء حول المصابيح واللوحات المتوهجة. إيقاف: هواء صاف، كما في اللعبة الأصلية" },
    /* 10.11.2026 вечер: свет комнат вкл/выкл (вкладка GRAPHICS, Experimental) */
    { "Room Lighting", "Свет комнат", "Raumbeleuchtung", "Iluminación de salas", "Éclairage des salles", "Iluminação das salas",
      "部屋の照明", "房间照明", "Illuminazione delle stanze", "إضاءة الغرف" },
    { "Light from the room's lamps, with shadows from walls and light bounced off surfaces. Off: the painted light of the original game",
      "Свет от ламп комнаты с тенями от стен и светом, отражённым от поверхностей. Выкл - нарисованный свет оригинала",
      "Licht der Lampen im Raum mit Schatten von Wänden und von Flächen zurückgeworfenem Licht. Aus: das gemalte Licht des Originalspiels",
      "Luz de las lámparas de la sala, con sombras de las paredes y luz reflejada por las superficies. No: la luz pintada del juego original",
      "Lumière des lampes de la salle, avec les ombres des murs et la lumière renvoyée par les surfaces. Non : la lumière peinte du jeu original",
      "Luz das lâmpadas da sala, com sombras das paredes e luz refletida pelas superfícies. Não: a luz pintada do jogo original",
      "部屋のランプの光。壁の影と面に反射した光もつきます。オフ:オリジナルの描かれた光",
      "房间灯具的光，带有墙壁的阴影和表面反射的光。关：原版游戏绘制的光照",
      "Luce delle lampade della stanza, con le ombre dei muri e la luce riflessa dalle superfici. No: la luce dipinta del gioco originale",
      "ضوء مصابيح الغرفة مع ظلال الجدران والضوء المنعكس عن الأسطح. إيقاف: الضوء المرسوم في اللعبة الأصلية" },
    /* 02.11.2026: прежний MSAA по выборкам - пунктом; фильтр текстур (только 3D); фильтр вывода (вкладка SCREEN) */
    { "MSAA Texture Smoothing", "Сглаживание текстур MSAA", "MSAA-Texturglättung", "Suavizado de texturas MSAA",
      "Lissage des textures MSAA", "Suavização de texturas MSAA", "MSAAテクスチャ平滑化", "MSAA 纹理平滑",
      "Smussatura texture MSAA", "تنعيم الخامات MSAA" },
    { "Only when Anti-Aliasing is MSAA. Also smooths see-through edges inside textures, such as grilles and fences, and fine texture detail. Much heavier on the video card",
      "Только когда в «Сглаживание» выбран MSAA. Сглаживает ещё и прозрачные края внутри текстур (решётки, сетки) и мелкие детали текстур. Сильно нагружает видеокарту",
      "Nur wenn Kantenglättung auf MSAA steht. Glättet auch durchsichtige Kanten in Texturen, etwa Gitter und Zäune, und feine Texturdetails. Belastet die Grafikkarte viel stärker",
      "Solo con Antialiasing en MSAA. También suaviza los bordes transparentes dentro de las texturas, como rejas y vallas, y los detalles finos. Exige mucho más a la tarjeta gráfica",
      "Seulement si l'Anticrénelage est sur MSAA. Lisse aussi les bords transparents dans les textures, comme les grilles et les clôtures, et les détails fins. Sollicite bien plus la carte graphique",
      "Só com Anti-aliasing em MSAA. Também suaviza as bordas transparentes dentro das texturas, como grades e cercas, e os detalhes finos. Exige muito mais da placa de vídeo",
      "アンチエイリアスがMSAAのときだけ。格子や金網などテクスチャ内の透明な縁と細かな模様もなめらかにします。ビデオカードの負荷が大きく増えます",
      "仅在抗锯齿为 MSAA 时有效。同时平滑纹理内部的透明边缘（如栅栏、铁丝网）和细小纹理细节。显卡负担大幅增加",
      "Solo con Anti-aliasing su MSAA. Smussa anche i bordi trasparenti dentro le texture, come grate e recinzioni, e i dettagli fini. Impegna molto di più la scheda video",
      "فقط عندما يكون تنعيم الحواف على MSAA. ينعم أيضًا الحواف الشفافة داخل الخامات، مثل الشبكات والأسوار، والتفاصيل الدقيقة. يأخذ وقتًا أكثر بكثير من بطاقة الرسومات" },
    { "Texture Filtering", "Фильтр текстур", "Texturfilterung", "Filtrado de texturas", "Filtrage des textures",
      "Filtragem de texturas", "テクスチャフィルタリング", "纹理过滤", "Filtro texture", "تصفية الخامات" },
    /* 05.11.2026: фильтр текстур - три вида (Nearest Neighbor / Bilinear / Sharp Bilinear), подсказки понятнее */
    { "How textures in the 3D world look. Nearest Neighbor: square pixels, as on the original console. Bilinear: smooth, slightly soft. Sharp Bilinear: square pixels with smooth edges. Menus and text stay sharp",
      "Как выглядят текстуры в 3D-мире. Ближайший сосед - квадратные пиксели, как на консоли. Билинейный - гладко, чуть мягко. Чёткий билинейный - квадратные пиксели с гладкими краями. Меню и текст остаются чёткими",
      "Wie Texturen in der 3D-Welt aussehen. Nächster Nachbar: eckige Pixel wie auf der Originalkonsole. Bilinear: glatt, etwas weich. Scharf bilinear: eckige Pixel mit glatten Kanten. Menüs und Text bleiben scharf",
      "Cómo se ven las texturas en el mundo 3D. Vecino más cercano: píxeles cuadrados, como en la consola original. Bilineal: suave, algo difuminado. Bilineal nítido: píxeles cuadrados con bordes suaves. Menús y textos siguen nítidos",
      "L'aspect des textures dans le monde 3D. Plus proche voisin : pixels carrés, comme sur la console d'origine. Bilinéaire : lisse, un peu flou. Bilinéaire net : pixels carrés aux bords lisses. Menus et textes restent nets",
      "Como as texturas aparecem no mundo 3D. Vizinho mais próximo: pixels quadrados, como no console original. Bilinear: suave, um pouco desfocado. Bilinear nítido: pixels quadrados com bordas suaves. Menus e textos continuam nítidos",
      "3Dのテクスチャの見え方。ニアレストネイバー:ゲーム機と同じ四角いピクセル。バイリニア:なめらか、少しぼやける。シャープバイリニア:四角いまま縁だけなめらか。メニューと文字はくっきり",
      "3D 世界中纹理的显示方式。最近邻：方块像素，与原版主机相同。双线性：平滑，略显柔和。锐利双线性：方块像素，边缘平滑。菜单和文字保持清晰",
      "Come appaiono le texture nel mondo 3D. Vicino più prossimo: pixel quadrati, come sulla console originale. Bilineare: morbido, un po' sfocato. Bilineare nitido: pixel quadrati con bordi morbidi. Menu e testi restano nitidi",
      "كيف تظهر الخامات في العالم ثلاثي الأبعاد. أقرب جار: بكسلات مربعة كما في الجهاز الأصلي. ثنائي الخطية: ناعم وفيه بعض الضبابية. ثنائي الخطية الحاد: بكسلات مربعة بحواف ناعمة. القوائم والنصوص تبقى حادة" },
    { "Screen Filter", "Фильтр экрана", "Bildschirmfilter", "Filtro de pantalla", "Filtre d'écran", "Filtro de tela",
      "画面フィルター", "画面滤镜", "Filtro schermo", "مرشح الشاشة" },
    { "How the finished picture is scaled to your screen. Bilinear: soft. Sharp Bilinear: crisp, all pixels the same size. Nearest Neighbor: crispest, but some pixels come out wider than others",
      "Как готовая картинка растягивается на экран. Билинейный - мягко. Чёткий билинейный - чётко, все пиксели одного размера. Ближайший сосед - резче всего, но часть пикселей выходит шире других",
      "Wie das fertige Bild auf den Bildschirm skaliert wird. Bilinear: weich. Scharf bilinear: klar, alle Pixel gleich groß. Nächster Nachbar: am schärfsten, aber manche Pixel werden breiter als andere",
      "Cómo se escala la imagen final a tu pantalla. Bilineal: suave. Bilineal nítido: nítido, todos los píxeles del mismo tamaño. Vecino más cercano: lo más nítido, pero algunos píxeles salen más anchos que otros",
      "Comment l'image finale est mise à l'échelle de votre écran. Bilinéaire : doux. Bilinéaire net : net, tous les pixels de même taille. Plus proche voisin : le plus net, mais certains pixels sont plus larges que d'autres",
      "Como a imagem final é ajustada à sua tela. Bilinear: suave. Bilinear nítido: nítido, todos os pixels do mesmo tamanho. Vizinho mais próximo: o mais nítido, mas alguns pixels ficam mais largos que outros",
      "完成した映像を画面に合わせて拡大する方法。バイリニア:やわらか。シャープバイリニア:くっきりで、すべてのピクセルが同じ大きさ。ニアレストネイバー:最もくっきりですが、一部のピクセルが他より広くなります",
      "最终画面缩放到屏幕的方式。双线性：柔和。锐利双线性：清晰，所有像素大小相同。最近邻：最清晰，但部分像素会比其他的宽",
      "Come l'immagine finale viene adattata allo schermo. Bilineare: morbido. Bilineare nitido: nitido, tutti i pixel della stessa dimensione. Vicino più prossimo: il più nitido, ma alcuni pixel risultano più larghi di altri",
      "كيف تُكبَّر الصورة النهائية على شاشتك. ثنائي الخطية: ناعم. ثنائي الخطية الحاد: حاد، وكل البكسلات بالحجم نفسه. أقرب جار: الأكثر حدة، لكن بعض البكسلات تظهر أعرض من غيرها" },
    { "Bilinear", "Билинейный", "Bilinear", "Bilineal", "Bilinéaire", "Bilinear", "バイリニア", "双线性", "Bilineare", "ثنائي الخطية" },
    { "Sharp Bilinear", "Чёткий билинейный", "Scharf bilinear", "Bilineal nítido", "Bilinéaire net", "Bilinear nítido",
      "シャープバイリニア", "锐利双线性", "Bilineare nitido", "ثنائي الخطية الحاد" },
    { "Nearest Neighbor", "Ближайший сосед", "Nächster Nachbar", "Vecino más cercano", "Plus proche voisin", "Vizinho mais próximo",
      "ニアレストネイバー", "最近邻", "Vicino più prossimo", "أقرب جار" },
    /* 27.09 (2): подраздел вкладки GRAPHICS — экспериментальные опции (тени, дымка) */
    { "Experimental", "Экспериментальные", "Experimentell", "Experimental", "Expérimental", "Experimental",
      "実験的機能", "实验性功能", "Sperimentale", "تجريبي" },
    /* степени затенения (род — по «затенение»); «2x/4x/8x» у сглаживания не переводятся */
    { "Low", "Слабое", "Niedrig", "Bajo", "Faible", "Baixo", "弱", "弱", "Basso", "منخفض" },
    { "Medium", "Среднее", "Mittel", "Medio", "Moyen", "Médio", "中", "中", "Medio", "متوسط" },
    { "High", "Сильное", "Hoch", "Alto", "Élevé", "Alto", "強", "强", "Alto", "مرتفع" },
    /* 15.11.2026 (проверка кода, Q1): строка «Graphics Preset» вкладки GRAPHICS. Ключи значений - заглавными: в атласе меню
     * значения и так рисуются заглавными, а «Low / Medium / High» выше заняты силой затенения с переводом по её роду */
    { "Graphics Preset", "Уровень графики", "Grafikprofil", "Perfil gráfico", "Profil graphique", "Perfil gráfico",
      "グラフィックプリセット", "画质预设", "Profilo grafico", "الإعداد المسبق للرسومات" },
    { "LOW", "Низкий", "Niedrig", "Bajo", "Faible", "Baixo", "低", "低", "Basso", "منخفض" },
    { "MEDIUM", "Средний", "Mittel", "Medio", "Moyen", "Médio", "中", "中", "Medio", "متوسط" },
    { "HIGH", "Высокий", "Hoch", "Alto", "Élevé", "Alto", "高", "高", "Alto", "مرتفع" },
    /* 15.11.2026 днём: было «For a weak video card» - в публичных текстах слов о слабых ПК нет (правило игрока 24.10) */
    { "The lightest settings: SMAA, low Ambient Occlusion; Shadows, Materials and Lamp Haze off",
      "Самые лёгкие настройки: SMAA, слабое затенение; тени, материалы и дымка у ламп выключены",
      "Die leichtesten Einstellungen: SMAA, niedrige Umgebungsverdeckung; Schatten, Materialien und Lampendunst aus",
      "Los ajustes más ligeros: SMAA, oclusión ambiental baja; sombras, materiales y neblina de luces desactivados",
      "Les réglages les plus légers : SMAA, occlusion ambiante faible ; ombres, matériaux et brume lumineuse désactivés",
      "As configurações mais leves: SMAA, oclusão de ambiente baixa; sombras, materiais e névoa das luzes desativados",
      "最も軽い設定:SMAA、アンビエントオクルージョン弱、影・マテリアル・ランプのもやはオフ",
      "最轻量的设置：SMAA，环境光遮蔽弱；阴影、材质和灯光雾气关闭",
      "Le impostazioni più leggere: SMAA, occlusione ambientale bassa; ombre, materiali e foschia delle luci disattivati",
      "أخف الإعدادات: SMAA، إطباق محيطي منخفض؛ الظلال والمواد وضباب المصابيح متوقفة" },
    { "The settings the game comes with: SMAA, medium Ambient Occlusion, Shadows on; Materials and Lamp Haze off",
      "Настройки, с которыми игра поставляется: SMAA, среднее затенение, тени включены; материалы и дымка у ламп выключены",
      "Die Einstellungen, mit denen das Spiel ausgeliefert wird: SMAA, mittlere Umgebungsverdeckung, Schatten an; Materialien und Lampendunst aus",
      "Los ajustes con los que viene el juego: SMAA, oclusión ambiental media, sombras activadas; materiales y neblina de luces desactivados",
      "Les réglages d'origine du jeu : SMAA, occlusion ambiante moyenne, ombres activées ; matériaux et brume lumineuse désactivés",
      "As configurações com que o jogo vem: SMAA, oclusão de ambiente média, sombras ativadas; materiais e névoa das luzes desativados",
      "ゲームの初期設定:SMAA、アンビエントオクルージョン中、影はオン、マテリアルとランプのもやはオフ",
      "游戏的默认设置：SMAA，环境光遮蔽中，阴影开启；材质和灯光雾气关闭",
      "Le impostazioni con cui il gioco viene fornito: SMAA, occlusione ambientale media, ombre attive; materiali e foschia delle luci disattivati",
      "الإعدادات التي تأتي بها اللعبة: SMAA، إطباق محيطي متوسط، الظلال مفعلة؛ المواد وضباب المصابيح متوقفة" },
    { "MSAA 4x, high Ambient Occlusion, Shadows, Materials and Lamp Haze on. Needs a stronger video card",
      "MSAA 4x, сильное затенение, тени, материалы и дымка у ламп включены. Нужна видеокарта помощнее",
      "MSAA 4x, hohe Umgebungsverdeckung, Schatten, Materialien und Lampendunst an. Braucht eine stärkere Grafikkarte",
      "MSAA 4x, oclusión ambiental alta, sombras, materiales y neblina de luces activados. Requiere una tarjeta gráfica más potente",
      "MSAA 4x, occlusion ambiante élevée, ombres, matériaux et brume lumineuse activés. Demande une carte graphique plus puissante",
      "MSAA 4x, oclusão de ambiente alta, sombras, materiais e névoa das luzes ativados. Exige uma placa de vídeo mais potente",
      "MSAA 4x、アンビエントオクルージョン強、影・マテリアル・ランプのもやはオン。より高性能なビデオカードが必要です",
      "MSAA 4x，环境光遮蔽强，阴影、材质和灯光雾气开启。需要性能更强的显卡",
      "MSAA 4x, occlusione ambientale alta, ombre, materiali e foschia delle luci attivi. Richiede una scheda video più potente",
      "MSAA 4x، إطباق محيطي مرتفع، الظلال والمواد وضباب المصابيح مفعلة. يحتاج إلى بطاقة رسومات أقوى" },
    { "Your own choice of the settings below",
      "Ваш собственный выбор настроек ниже",
      "Deine eigene Auswahl der Einstellungen unten",
      "Tu propia selección de los ajustes de abajo",
      "Votre propre choix des réglages ci-dessous",
      "Sua própria escolha das configurações abaixo",
      "下の設定を自分で選んだ状態です",
      "由你自行选择下方的各项设置",
      "La tua scelta personale delle impostazioni qui sotto",
      "اختيارك الخاص للإعدادات أدناه" },
    /* 15.09 вечер: «Crosshair On Target» и «Aim Focus» убраны из меню — всегда включены */
    /* значения */
    { "Windowed", "Окно", "Fenster", "Ventana", "Fenêtré", "Janela", "ウィンドウ", "窗口", "Finestra", "نافذة" },
    { "Borderless", "Без рамки", "Randlos", "Sin bordes", "Sans bordure", "Sem bordas", "ボーダーレス", "无边框",
      "Senza bordi", "بلا حواف" },
    { "Fullscreen", "Полный экран", "Vollbild", "Pantalla completa", "Plein écran", "Tela cheia", "フルスクリーン", "全屏",
      "Schermo intero", "ملء الشاشة" },
    /* соотношение сторон (15.09 ночь): «4:3», «16:9» и прочие формы не переводятся; 10.10 - «16:9, интерфейс 4:3» убран
     * (строка Stretch Interface) */
    /* тип игры (15.09 вечер): род — по «тип игры» */
    { "Modern", "Современный", "Modern", "Moderno", "Moderne", "Moderno", "モダン", "现代", "Moderno", "حديث" },
    { "Original", "Оригинальный", "Original", "Original", "Original", "Original", "オリジナル", "原版", "Originale", "أصلي" },
    { "Toggle", "Переключение", "Umschalten", "Alternar", "Bascule", "Alternar", "切り替え", "切换", "Alterna", "تبديل" },
    { "Hold", "Удержание", "Halten", "Mantener", "Maintien", "Segurar", "長押し", "按住", "Tieni premuto", "ضغط مستمر" },
    { "On", "Вкл", "An", "Sí", "Oui", "Sim", "オン", "开", "Sì", "تشغيل" },
    { "Off", "Выкл", "Aus", "No", "Non", "Não", "オフ", "关", "No", "إيقاف" },
    { "Per Weapon", "По оружию", "Je Waffe", "Por arma", "Par arme", "Por arma", "武器ごと", "按武器", "Per arma",
      "حسب السلاح" },
    { "Dot", "Точка", "Punkt", "Punto", "Point", "Ponto", "ドット", "圆点", "Punto", "نقطة" },
    { "Cross", "Перекрестие", "Kreuz", "Cruz", "Croix", "Cruz", "十字", "十字", "Croce", "تقاطع" },
    /* сообщения внизу меню */
    { "Applies after a restart", "Применится после перезапуска", "Gilt nach einem Neustart", "Se aplica tras reiniciar",
      "S'applique après un redémarrage", "Aplica-se após reiniciar", "再起動後に反映されます", "重启后生效",
      "Si applica dopo il riavvio", "يطبق بعد إعادة التشغيل" },
    { "Press ENTER to apply", "Нажмите ENTER, чтобы применить", "ENTER zum Übernehmen drücken", "Pulsa ENTER para aplicar",
      "Appuyez sur ENTRÉE pour appliquer", "Pressione ENTER para aplicar", "ENTER で適用", "按 ENTER 应用",
      "Premi INVIO per applicare", "اضغط ENTER للتطبيق" },
    { "Could not write dc_user.cfg", "Не удалось записать dc_user.cfg", "dc_user.cfg konnte nicht geschrieben werden",
      "No se pudo escribir dc_user.cfg", "Impossible d'écrire dc_user.cfg", "Não foi possível gravar dc_user.cfg",
      "dc_user.cfg を書き込めませんでした", "无法写入 dc_user.cfg", "Impossibile scrivere dc_user.cfg", "تعذرت كتابة dc_user.cfg" },
    { "Settings saved", "Настройки сохранены", "Einstellungen gespeichert", "Ajustes guardados",
      "Paramètres enregistrés", "Configurações salvas", "設定を保存しました", "设置已保存", "Impostazioni salvate",
      "تم حفظ الإعدادات" },
    { "Available in the game world only", "Доступно только в игре - не в меню и не в роликах",
      "Nur in der Spielwelt verfügbar", "Solo disponible en el mundo del juego", "Disponible uniquement en jeu",
      "Disponível apenas no mundo do jogo", "ゲーム中のみ使用できます", "仅在游戏世界中可用", "Disponibile solo nel mondo di gioco",
      "متاح في عالم اللعبة فقط" },
    { "Opening the game's screen...", "Открываю экран игры...", "Spielbildschirm wird geöffnet...",
      "Abriendo la pantalla del juego...", "Ouverture de l'écran du jeu...", "Abrindo a tela do jogo...",
      "ゲーム画面を開いています...", "正在打开游戏画面...", "Apertura della schermata del gioco...", "جار فتح شاشة اللعبة..." },
    { "TAB/Q tabs   arrows/WASD select   ENTER change   ESC back   |   L1/R1   Cross   Circle",
      "TAB/Q вкладки   стрелки/WASD выбор   ENTER изменить   ESC назад   |   L1/R1   Крест   Круг",
      "TAB/Q Reiter   Pfeile/WASD Auswahl   ENTER ändern   ESC zurück   |   L1/R1   Kreuz   Kreis",
      "TAB/Q pestañas   flechas/WASD elegir   ENTER cambiar   ESC atrás   |   L1/R1   Cruz   Círculo",
      "TAB/Q onglets   flèches/WASD choisir   ENTRÉE modifier   ÉCHAP retour   |   L1/R1   Croix   Rond",
      "TAB/Q abas   setas/WASD escolher   ENTER mudar   ESC voltar   |   L1/R1   X   Círculo",
      "TAB/Q タブ   矢印/WASD 選択   ENTER 変更   ESC 戻る   |   L1/R1   ×   ○",
      "TAB/Q 标签   方向键/WASD 选择   ENTER 更改   ESC 返回   |   L1/R1   ×   ○",
      "TAB/Q schede   frecce/WASD scegli   INVIO cambia   ESC indietro   |   L1/R1   Croce   Cerchio",
      "TAB/Q تبويب   الأسهم/WASD اختيار   ENTER تغيير   ESC رجوع   |   L1/R1   إكس   دائرة" },
    /* 01.12.2026: the same line of the text menu when the gamepad was the last thing pressed */
    { "L1/R1 tabs   D-pad select   Left/Right change   Cross/A confirm   Circle/B back",
      "L1/R1 вкладки   крестовина выбор   влево/вправо изменить   Крест/A подтвердить   Круг/B назад",
      "L1/R1 Reiter   Steuerkreuz Auswahl   links/rechts ändern   Kreuz/A bestätigen   Kreis/B zurück",
      "L1/R1 pestañas   cruceta elegir   izquierda/derecha cambiar   Cruz/A confirmar   Círculo/B atrás",
      "L1/R1 onglets   croix choisir   gauche/droite modifier   Croix/A valider   Rond/B retour",
      "L1/R1 abas   direcional escolher   esquerda/direita mudar   X/A confirmar   Círculo/B voltar",
      "L1/R1 タブ   十字キー 選択   左右 変更   ×/A 決定   ○/B 戻る",
      "L1/R1 标签   方向键 选择   左右 更改   ×/A 确认   ○/B 返回",
      "L1/R1 schede   croce scegli   sinistra/destra cambia   Croce/A conferma   Cerchio/B indietro",
      "L1/R1 تبويب   أزرار الاتجاه اختيار   يسار/يمين تغيير   إكس/A تأكيد   دائرة/B رجوع" },
    /* подсказка пропуска сцены */
    { "Skip", "Пропустить", "Überspringen", "Omitir", "Passer", "Pular", "スキップ", "跳过", "Salta", "تخطي" },
    { "Skipping...", "Пропускаем...", "Wird übersprungen...", "Omitiendo...", "Passage...", "Pulando...",
      "スキップ中...", "正在跳过...", "Salto in corso...", "جار التخطي..." },
    { "Skipped", "Пропущено", "Übersprungen", "Omitido", "Passé", "Pulado", "スキップしました", "已跳过", "Saltato", "تم التخطي" },
    { "SPACE", "ПРОБЕЛ", "LEERTASTE", "ESPACIO", "ESPACE", "ESPAÇO", "スペース", "空格", "SPAZIO", "مسافة" },
    /* ⭐ 04.10 (вечер, 6): назначения кнопок — шаблон раскладки, подстраницы клавиатуры и геймпада */
    { "Button Layout", "Шаблон раскладки", "Steuerungsvorlage", "Esquema de botones", "Modèle de commandes",
      "Modelo de controles", "ボタン配置", "按键方案", "Schema dei tasti", "مخطط الأزرار" },
    { "For the current game type (GAME tab). Original: the buttons of the 1999 game and its PC version. Modern: like the Resident Evil remakes. Custom: your own - change any button below",
      "Для текущего типа игры (вкладка ИГРА). Оригинальный - кнопки игры 1999 года и её PC-версии. Современный - как в ремейках Resident Evil. Свой - ваш: любую кнопку можно поменять ниже",
      "Für die aktuelle Spielart (Reiter SPIEL). Original: die Tasten des Spiels von 1999 und seiner PC-Version. Modern: wie in den Resident-Evil-Remakes. Benutzerdefiniert: eigene Belegung - jede Taste unten änderbar",
      "Para el tipo de juego actual (pestaña JUEGO). Original: los botones del juego de 1999 y su versión de PC. Moderno: como en los remakes de Resident Evil. Personalizado: el tuyo, cambia cualquier botón abajo",
      "Pour le type de jeu actuel (onglet JEU). Original : les touches du jeu de 1999 et de sa version PC. Moderne : comme les remakes de Resident Evil. Personnalisé : le vôtre, chaque touche se modifie ci-dessous",
      "Para o tipo de jogo atual (aba JOGO). Original: os botões do jogo de 1999 e de sua versão para PC. Moderno: como nos remakes de Resident Evil. Personalizado: o seu, qualquer botão pode ser trocado abaixo",
      "現在のゲームタイプ用(ゲームタブ)。オリジナル:1999年版とそのPC版のボタン。モダン:バイオハザードのリメイク風。カスタム:下で自由に変更できます",
      "用于当前游戏类型（游戏标签）。原版：1999 年原版及其 PC 版的按键。现代：类似生化危机重制版。自定义：可在下方任意更改按键",
      "Per il tipo di gioco attuale (scheda GIOCO). Originale: i tasti del gioco del 1999 e della sua versione PC. Moderno: come nei remake di Resident Evil. Personalizzato: il tuo, cambia qualsiasi tasto qui sotto",
      "لنمط اللعب الحالي (تبويب اللعبة). أصلي: أزرار لعبة 1999 ونسختها للحاسوب. حديث: مثل نسخ Resident Evil المعاد إنتاجها. مخصص: مخططك الخاص - غير أي زر أدناه" },
    { "Custom", "Свой", "Benutzerdefiniert", "Personalizado", "Personnalisé", "Personalizado", "カスタム", "自定义",
      "Personalizzato", "مخصص" },
    { "Keyboard & Mouse", "Клавиатура и мышь", "Tastatur & Maus", "Teclado y ratón", "Clavier et souris",
      "Teclado e mouse", "キーボード & マウス", "键盘与鼠标", "Tastiera e mouse", "لوحة المفاتيح والماوس" },
    { "Keys and mouse buttons for every action of the current layout",
      "Клавиши и кнопки мыши для каждого действия текущей раскладки",
      "Tasten und Maustasten für jede Aktion der aktuellen Belegung",
      "Teclas y botones del ratón para cada acción del esquema actual",
      "Touches et boutons de la souris pour chaque action de la disposition actuelle",
      "Teclas e botões do mouse para cada ação do modelo atual",
      "現在の配置での各操作のキーとマウスボタン", "当前方案中每个动作的按键和鼠标按钮", "Tasti e pulsanti del mouse per ogni azione dello schema attuale",
      "مفاتيح وأزرار الماوس لكل إجراء في المخطط الحالي" },
    { "Gamepad", "Геймпад", "Gamepad", "Mando", "Manette", "Controle", "ゲームパッド", "手柄", "Controller", "وحدة التحكم" },
    { "Gamepad buttons for every action of the current layout. Sticks: left - movement, right - camera",
      "Кнопки геймпада для каждого действия текущей раскладки. Стики: левый - движение, правый - камера",
      "Gamepad-Tasten für jede Aktion der aktuellen Belegung. Sticks: links Bewegung, rechts Kamera",
      "Botones del mando para cada acción del esquema actual. Sticks: izquierdo, movimiento; derecho, cámara",
      "Boutons de la manette pour chaque action de la disposition actuelle. Sticks : gauche, déplacement ; droit, caméra",
      "Botões do controle para cada ação do modelo atual. Analógicos: esquerdo, movimento; direito, câmera",
      "現在の配置での各操作のゲームパッドボタン。スティック:左は移動、右はカメラ", "当前方案中每个动作的手柄按键。摇杆：左为移动，右为镜头",
      "Pulsanti del controller per ogni azione dello schema attuale. Stick: sinistro - movimento, destro - telecamera",
      "أزرار وحدة التحكم لكل إجراء في المخطط الحالي. العصوان: اليسرى - الحركة، اليمنى - الكاميرا" },
    { "KEYBOARD & MOUSE", "КЛАВИАТУРА И МЫШЬ", "TASTATUR & MAUS", "TECLADO Y RATÓN", "CLAVIER ET SOURIS",
      "TECLADO E MOUSE", "キーボード & マウス", "键盘与鼠标", "TASTIERA E MOUSE", "لوحة المفاتيح والماوس" },
    { "GAMEPAD", "ГЕЙМПАД", "GAMEPAD", "MANDO", "MANETTE", "CONTROLE", "ゲームパッド", "手柄", "CONTROLLER", "وحدة التحكم" },
    /* ⭐ 10.10.2026: раскладки обоих типов игры по устройствам (строка «For Game Type» вверху подстраниц) */
    { "Keys and mouse buttons of each game type, Modern and Original: its layout and every action",
      "Клавиши и кнопки мыши для каждого типа игры, современного и оригинального: его раскладка и каждое действие",
      "Tasten und Maustasten jeder Spielart, Modern und Original: ihre Belegung und jede Aktion",
      "Teclas y botones del ratón de cada tipo de juego, moderno y original: su esquema y cada acción",
      "Touches et boutons de la souris de chaque type de jeu, moderne et original : sa disposition et chaque action",
      "Teclas e botões do mouse de cada tipo de jogo, moderno e original: seu modelo e cada ação",
      "モダンとオリジナル、各ゲームタイプのキーとマウスボタン:配置と各操作",
      "现代与原版两种游戏类型各自的按键和鼠标按钮：方案与每个动作",
      "Tasti e pulsanti del mouse di ogni tipo di gioco, Moderno e Originale: il suo schema e ogni azione",
      "مفاتيح وأزرار الماوس لكل نمط لعب، حديث وأصلي: مخططه وكل إجراء" },
    { "Gamepad buttons of each game type, Modern and Original: its layout and every action",
      "Кнопки геймпада для каждого типа игры, современного и оригинального: его раскладка и каждое действие",
      "Gamepad-Tasten jeder Spielart, Modern und Original: ihre Belegung und jede Aktion",
      "Botones del mando de cada tipo de juego, moderno y original: su esquema y cada acción",
      "Boutons de la manette de chaque type de jeu, moderne et original : sa disposition et chaque action",
      "Botões do controle de cada tipo de jogo, moderno e original: seu modelo e cada ação",
      "モダンとオリジナル、各ゲームタイプのゲームパッドボタン:配置と各操作",
      "现代与原版两种游戏类型各自的手柄按键：方案与每个动作",
      "Pulsanti del controller di ogni tipo di gioco, Moderno e Originale: il suo schema e ogni azione",
      "أزرار وحدة التحكم لكل نمط لعب، حديث وأصلي: مخططه وكل إجراء" },
    { "For Game Type", "Для типа игры", "Für Spielart", "Para el tipo de juego", "Pour le type de jeu", "Para o tipo de jogo",
      "対象ゲームタイプ", "适用游戏类型", "Per il tipo di gioco", "لنمط اللعب" },
    { "Whose buttons to show and change: the Modern or the Original game type - each has its own layout. The game type itself is chosen on the GAME tab",
      "Чьи кнопки показать и менять: современного или оригинального типа игры - у каждого своя раскладка. Сам тип игры выбирается на вкладке ИГРА",
      "Wessen Tasten angezeigt und geändert werden: moderne oder originale Spielart - jede hat ihre eigene Belegung. Die Spielart selbst wird im Reiter SPIEL gewählt",
      "De qué tipo de juego mostrar y cambiar los botones: moderno u original; cada uno tiene su propio esquema. El tipo de juego se elige en la pestaña JUEGO",
      "Les touches de quel type de jeu afficher et modifier : moderne ou original - chacun a sa propre disposition. Le type de jeu se choisit dans l'onglet JEU",
      "De qual tipo de jogo mostrar e trocar os botões: moderno ou original - cada um tem seu próprio modelo. O tipo de jogo é escolhido na aba JOGO",
      "表示・変更するボタンのゲームタイプ:モダンかオリジナル(それぞれ別の配置)。ゲームタイプ自体はゲームタブで選びます",
      "显示并修改哪种游戏类型的按键：现代或原版，各有自己的方案。游戏类型本身在“游戏”标签中选择",
      "Di quale tipo di gioco mostrare e cambiare i tasti: Moderno od Originale, ognuno ha il suo schema. Il tipo di gioco si sceglie nella scheda GIOCO",
      "أزرار أي نمط تعرض وتغير: الحديث أو الأصلي - لكل منهما مخططه. ويختار نمط اللعب نفسه في تبويب اللعبة" },
    { "Classic keys: WASD or the arrows walk, Shift runs, Caps Lock is Run (Toggle), Q or X turns around, the right mouse button aims and the left one shoots",
      "Классические клавиши: WASD или стрелки - ходьба, Shift - бег, Caps Lock - бег переключением, Q или X - разворот, правая кнопка мыши - прицел, левая - выстрел",
      "Klassische Tasten: WASD oder die Pfeiltasten zum Gehen, Umschalt zum Laufen, Feststelltaste für Laufen (umschalten), Q oder X zum Umdrehen, rechte Maustaste zielt, linke schießt",
      "Teclas clásicas: WASD o las flechas para caminar, Mayús para correr, Bloq Mayús para Correr (alternar), Q o X para darse la vuelta; el botón derecho del ratón apunta y el izquierdo dispara",
      "Touches classiques : WASD ou les flèches pour marcher, Maj pour courir, Verr. Maj pour Courir (bascule), Q ou X pour faire demi-tour ; le clic droit vise et le clic gauche tire",
      "Teclas clássicas: WASD ou as setas para andar, Shift para correr, Caps Lock para Correr (alternar), Q ou X para dar meia-volta; o botão direito do mouse mira e o esquerdo atira",
      "クラシック:WASDか矢印キーで移動、Shiftでダッシュ、Caps Lockでダッシュ切替、QかXで振り向き、右クリックで構え、左クリックで撃ちます",
      "经典按键：WASD 或方向键移动，Shift 奔跑，Caps Lock 切换奔跑，Q 或 X 转身，鼠标右键瞄准，左键射击",
      "Tasti classici: WASD o le frecce per camminare, Shift per correre, Bloc Maiusc per Corsa (alterna), Q o X per voltarsi, il tasto destro del mouse mira e il sinistro spara",
      "مفاتيح كلاسيكية: WASD أو الأسهم للمشي، Shift للركض، Caps Lock للركض (تبديل)، Q أو X للاستدارة، زر الماوس الأيمن للتصويب والأيسر لإطلاق النار" },
    { "As in today's remakes and remasters: WASD walk, Shift or Space runs, X turns around, the right mouse button aims and the left one shoots",
      "Как в нынешних ремейках и ремастерах: WASD - ходьба, Shift или пробел - бег, X - разворот, правая кнопка мыши - прицел, левая - выстрел",
      "Wie in heutigen Remakes und Remastern: WASD zum Gehen, Umschalt oder Leertaste zum Laufen, X zum Umdrehen, rechte Maustaste zielt, linke schießt",
      "Como en los remakes y remasters actuales: WASD para caminar, Mayús o Espacio para correr, X para darse la vuelta; el botón derecho del ratón apunta y el izquierdo dispara",
      "Comme les remakes et remasters actuels : WASD pour marcher, Maj ou Espace pour courir, X pour faire demi-tour ; le clic droit vise et le clic gauche tire",
      "Como nos remakes e remasters atuais: WASD para andar, Shift ou Espaço para correr, X para dar meia-volta; o botão direito do mouse mira e o esquerdo atira",
      "現在のリメイク・リマスター風:WASDで移動、ShiftかSpaceでダッシュ、Xで振り向き、右クリックで構え、左クリックで撃ちます",
      "类似如今的重制版和高清版：WASD 移动，Shift 或空格奔跑，X 转身，鼠标右键瞄准，左键射击",
      "Come nei remake e remaster di oggi: WASD per camminare, Shift o Spazio per correre, X per voltarsi, il tasto destro del mouse mira e il sinistro spara",
      "كما في نسخ اليوم المعاد إنتاجها والمحسنة: WASD للمشي، Shift أو المسافة للركض، X للاستدارة، زر الماوس الأيمن للتصويب والأيسر لإطلاق النار" },
    { "Your own buttons: change any of them below",
      "Свои клавиши: любую можно поменять ниже",
      "Eigene Belegung: jede Taste unten änderbar",
      "Tus propias teclas: cambia cualquiera abajo",
      "Vos propres touches : chacune se modifie ci-dessous",
      "Suas próprias teclas: troque qualquer uma abaixo",
      "自分の配置:下で自由に変更できます",
      "自定义按键：可在下方任意更改", "I tuoi tasti: cambia quelli che vuoi qui sotto", "أزرارك الخاصة: غير أيا منها أدناه" },
    { "Original: the buttons of the 1999 game, one to one. Modern: as in today's remakes and remasters. Custom: your own - change any button below",
      "Оригинальный - кнопки игры 1999 года один в один. Современный - как в нынешних ремейках и ремастерах. Свой - ваш: любую кнопку можно поменять ниже",
      "Original: die Tasten des Spiels von 1999, eins zu eins. Modern: wie in heutigen Remakes und Remastern. Benutzerdefiniert: eigene Belegung - jede Taste unten änderbar",
      "Original: los botones del juego de 1999, tal cual. Moderno: como en los remakes y remasters actuales. Personalizado: el tuyo, cambia cualquier botón abajo",
      "Original : les boutons du jeu de 1999, à l'identique. Moderne : comme les remakes et remasters actuels. Personnalisé : le vôtre, chaque touche se modifie ci-dessous",
      "Original: os botões do jogo de 1999, iguais. Moderno: como nos remakes e remasters atuais. Personalizado: o seu, qualquer botão pode ser trocado abaixo",
      "オリジナル:1999年版のボタンそのまま。モダン:現在のリメイク・リマスター風。カスタム:下で自由に変更できます",
      "原版：与 1999 年原版完全相同的按键。现代：类似如今的重制版和高清版。自定义：可在下方任意更改按键",
      "Originale: i tasti del gioco del 1999, identici. Moderno: come nei remake e remaster di oggi. Personalizzato: il tuo, cambia qualsiasi tasto qui sotto",
      "أصلي: أزرار لعبة 1999 كما هي. حديث: كما في نسخ اليوم المعاد إنتاجها والمحسنة. مخصص: مخططك الخاص - غير أي زر أدناه" },
    { "Back to the default layout for the game type chosen above",
      "Вернуть раскладку по умолчанию для выбранного выше типа игры",
      "Zurück zur Standardbelegung der oben gewählten Spielart",
      "Volver al esquema por defecto del tipo de juego elegido arriba",
      "Revenir à la disposition par défaut du type de jeu choisi ci-dessus",
      "Voltar ao modelo padrão do tipo de jogo escolhido acima",
      "上で選んだゲームタイプの初期配置に戻します",
      "恢复上方所选游戏类型的默认方案", "Torna allo schema predefinito per il tipo di gioco scelto sopra",
      "العودة إلى المخطط الافتراضي لنمط اللعب المختار أعلاه" },
    { "Toggle Run Button", "Кнопка бега переключением", "Taste »Laufen umschalten«", "Botón de correr (alternar)",
      "Touche course (bascule)", "Botão de correr (alternar)", "ダッシュ切替ボタン", "切换奔跑按键", "Tasto corsa (alterna)",
      "زر الركض بالتبديل" },
    { "How the Run (Toggle) button works: L3 in the Modern gamepad layout, Caps Lock in the Original keyboard layout. Toggle: Regina runs until she stops or raises the weapon. Hold: only while it is held down",
      "Как работает кнопка «Бег переключением»: L3 в современной раскладке геймпада, Caps Lock в оригинальной раскладке клавиатуры. Переключение - Регина бежит, пока не остановится или не поднимет оружие. Удержание - только пока кнопка нажата",
      "So wirkt die Taste »Laufen umschalten«: L3 im modernen Gamepad-Layout, Caps Lock im originalen Tastatur-Layout. Umschalten: Regina läuft, bis sie stehen bleibt oder die Waffe hebt. Halten: nur solange sie gedrückt ist",
      "Cómo funciona el botón Correr (alternar): L3 en el esquema moderno del mando, Caps Lock en el esquema original del teclado. Alternar: Regina corre hasta que se detiene o alza el arma. Mantener: solo mientras lo mantienes pulsado",
      "Fonctionnement de la touche Course (bascule) : L3 dans la disposition moderne de la manette, Caps Lock dans la disposition originale du clavier. Bascule : Regina court jusqu'à s'arrêter ou lever son arme. Maintien : seulement tant qu'elle est enfoncée",
      "Como funciona o botão Correr (alternar): L3 no modelo moderno do controle, Caps Lock no modelo original do teclado. Alternar: Regina corre até parar ou erguer a arma. Segurar: só enquanto estiver pressionado",
      "「ダッシュ切替」ボタンの動作(モダンのゲームパッド配置では L3、オリジナルのキーボード配置では Caps Lock)。切り替え:止まるか武器を構えるまで走り続けます。長押し:押している間だけ走ります",
      "“切换奔跑”按键的方式（现代手柄方案中为 L3，原版键盘方案中为 Caps Lock）。切换：瑞吉娜持续奔跑，直到停下或举起武器。按住：仅在按住时奔跑",
      "Come funziona il tasto Corsa (alterna): L3 nello schema Moderno del gamepad, Caps Lock nello schema Originale della tastiera. Alterna: Regina corre finché non si ferma o alza l'arma. Tieni premuto: solo finché lo tieni premuto",
      "كيف يعمل زر الركض (تبديل): L3 في المخطط الحديث لذراع التحكم، وCaps Lock في المخطط الأصلي للوحة المفاتيح. تبديل: تركض ريجينا حتى تتوقف أو ترفع السلاح. ضغط مستمر: فقط ما دام مضغوطا" },
    /* действия (строки подстраниц) и их группы */
    { "Movement", "Движение", "Bewegung", "Movimiento", "Déplacement", "Movimento", "移動", "移动", "Movimento", "الحركة" },
    { "Combat", "Бой", "Kampf", "Combate", "Combat", "Combate", "戦闘", "战斗", "Combattimento", "القتال" },
    { "Actions & Menus", "Действия и меню", "Aktionen & Menüs", "Acciones y menús", "Actions et menus", "Ações e menus",
      "アクションとメニュー", "行动与菜单", "Azioni e menu", "الإجراءات والقوائم" },
    { "Move Forward", "Вперёд", "Vorwärts", "Avanzar", "Avancer", "Avançar", "前進", "前进", "Avanti", "التقدم للأمام" },
    { "Move Backward", "Назад", "Rückwärts", "Retroceder", "Reculer", "Recuar", "後退", "后退", "Indietro",
      "الرجوع للخلف" },
    { "Move Left", "Влево", "Links", "Izquierda", "Gauche", "Esquerda", "左", "向左", "Sinistra", "التحرك يسارا" },
    { "Move Right", "Вправо", "Rechts", "Derecha", "Droite", "Direita", "右", "向右", "Destra", "التحرك يمينا" },
    /* 01.11: Move Left / Move Right при танковом движении (opt_title) */
    { "Turn Left", "Поворот влево", "Links drehen", "Girar a la izquierda", "Tourner à gauche", "Virar à esquerda", "左旋回", "向左转", "Gira a sinistra", "الاستدارة يسارا" },
    { "Turn Right", "Поворот вправо", "Rechts drehen", "Girar a la derecha", "Tourner à droite", "Virar à direita", "右旋回", "向右转", "Gira a destra", "الاستدارة يمينا" },
    { "Run (Hold)", "Бег, пока держишь", "Laufen (halten)", "Correr (mantener)", "Courir (maintenir)", "Correr (segurar)",
      "押している間ダッシュ", "按住奔跑", "Corsa (tieni premuto)", "الركض (ضغط مستمر)" },
    { "Run (Toggle)", "Бег переключением", "Laufen (umschalten)", "Correr (alternar)", "Courir (bascule)", "Correr (alternar)",
      "ダッシュ切替", "切换奔跑", "Corsa (alterna)", "الركض (تبديل)" },
    { "Quick Turn", "Разворот на 180°", "180°-Drehung", "Giro de 180°", "Demi-tour", "Giro de 180°", "180°ターン", "180°转身",
      "Giro di 180°", "استدارة سريعة" },
    { "Aim", "Прицел", "Zielen", "Apuntar", "Viser", "Mirar", "構える", "瞄准", "Mira", "التصويب" },
    { "Fire", "Выстрел", "Schießen", "Disparar", "Tirer", "Atirar", "射撃", "射击", "Spara", "إطلاق النار" },
    { "Switch Target", "Смена цели", "Ziel wechseln", "Cambiar objetivo", "Changer de cible", "Trocar alvo", "ターゲット切替", "切换目标",
      "Cambia bersaglio", "تبديل الهدف" },
    { "Action / Confirm", "Действие / подтвердить", "Aktion / Bestätigen", "Acción / Confirmar", "Action / Valider",
      "Ação / Confirmar", "アクション / 決定", "行动 / 确认", "Azione / Conferma", "إجراء / تأكيد" },
    { "Inventory", "Инвентарь", "Inventar", "Inventario", "Inventaire", "Inventário", "インベントリ", "物品栏", "Inventario",
      "المخزون" },
    { "Cancel", "Отмена", "Abbrechen", "Cancelar", "Annuler", "Cancelar", "キャンセル", "取消", "Annulla", "إلغاء" },
    { "Pause", "Пауза", "Pause", "Pausa", "Pause", "Pausa", "ポーズ", "暂停", "Pausa", "إيقاف مؤقت" },
    { "OPTION Menu", "Меню OPTION", "OPTION-Menü", "Menú OPTION", "Menu OPTION", "Menu OPTION", "OPTIONメニュー", "OPTION 菜单",
      "Menu OPTION", "قائمة OPTION" },
    /* 25.10.2026 ночь: смена типа игры (была клавишей O мимо раскладки) - действие раскладки */
    { "Switch Game Type", "Сменить тип игры", "Spielart wechseln", "Cambiar tipo de juego", "Changer de type de jeu",
      "Trocar tipo de jogo", "ゲームタイプ切替", "切换游戏类型", "Cambia tipo di gioco", "تبديل نمط اللعب" },
    /* 25.10.2026 вечер: быстрые сохранения - действия раскладки (подписи клавиш - Delete, Page Up, F1... - не переводятся) */
    { "Quicksaves", "Быстрые сохранения", "Schnellspeicherstände", "Guardados rápidos", "Sauvegardes rapides",
      "Salvamentos rápidos", "クイックセーブ・ロード", "快速存读档", "Salvataggi rapidi", "الحفظ السريع" },
    { "Quick Save", "Быстрое сохранение", "Schnellspeichern", "Guardado rápido", "Sauvegarde rapide", "Salvamento rápido",
      "クイックセーブ", "快速存档", "Salvataggio rapido", "حفظ سريع" },
    { "Quick Load", "Быстрая загрузка", "Schnellladen", "Carga rápida", "Chargement rapide", "Carregamento rápido",
      "クイックロード", "快速读档", "Caricamento rapido", "تحميل سريع" },
    { "Next Slot", "Следующий слот", "Nächster Slot", "Ranura siguiente", "Emplacement suivant", "Próximo slot",
      "次のスロット", "下一个存档位", "Slot successivo", "الخانة التالية" },
    { "Previous Slot", "Предыдущий слот", "Vorheriger Slot", "Ranura anterior", "Emplacement précédent", "Slot anterior",
      "前のスロット", "上一个存档位", "Slot precedente", "الخانة السابقة" },
    /* 04.11.2026 (GitHub #19): быстрые слоты - действия раскладки */
    { "Next Weapon", "Следующее оружие", "Nächste Waffe", "Arma siguiente", "Arme suivante", "Próxima arma",
      "次の武器", "下一把武器", "Arma successiva", "السلاح التالي" },
    { "Previous Weapon", "Предыдущее оружие", "Vorherige Waffe", "Arma anterior", "Arme précédente", "Arma anterior",
      "前の武器", "上一把武器", "Arma precedente", "السلاح السابق" },
    { "Weapon 1", "Оружие 1", "Waffe 1", "Arma 1", "Arme 1", "Arma 1", "武器1", "武器1", "Arma 1", "السلاح 1" },
    { "Weapon 2", "Оружие 2", "Waffe 2", "Arma 2", "Arme 2", "Arma 2", "武器2", "武器2", "Arma 2", "السلاح 2" },
    { "Weapon 3", "Оружие 3", "Waffe 3", "Arma 3", "Arme 3", "Arma 3", "武器3", "武器3", "Arma 3", "السلاح 3" },
    { "Weapon 4", "Оружие 4", "Waffe 4", "Arma 4", "Arme 4", "Arma 4", "武器4", "武器4", "Arma 4", "السلاح 4" },
    { "Switch Ammo", "Сменить патроны", "Munition wechseln", "Cambiar munición", "Changer de munitions", "Trocar munição",
      "弾薬切替", "切换弹药", "Cambia munizioni", "تبديل الذخيرة" },
    { "Reload", "Перезарядка", "Nachladen", "Recargar", "Recharger", "Recarregar", "リロード", "装填", "Ricarica",
      "إعادة التلقيم" },
    { "Quick Heal", "Быстрое лечение", "Schnellheilung", "Curación rápida", "Soin rapide", "Cura rápida",
      "クイック回復", "快速治疗", "Cura rapida", "علاج سريع" },
    /* 21.11.2026: карта отдельной кнопкой (M / Y / △) - действие раскладки */
    { "Map", "Карта", "Karte", "Mapa", "Carte", "Mapa", "マップ", "地图", "Mappa", "الخريطة" },
    { "Restore Defaults", "Вернуть по умолчанию", "Standard wiederherstellen", "Restaurar valores", "Rétablir par défaut",
      "Restaurar padrão", "初期設定に戻す", "恢复默认", "Ripristina predefiniti", "استعادة الافتراضيات" },
    /* 11.10.2026: сброс вкладки настроек («у каждого раздела кнопку - сбросить до дефолта») */
    { "Every setting on this tab goes back to its default value",
      "Все настройки этой вкладки вернутся к значениям по умолчанию",
      "Alle Einstellungen dieser Registerkarte werden auf ihre Standardwerte zurückgesetzt",
      "Todos los ajustes de esta pestaña vuelven a su valor por defecto",
      "Tous les réglages de cet onglet reviennent à leur valeur par défaut",
      "Todas as configurações desta aba voltam ao valor padrão",
      "このタブの設定をすべて初期値に戻します",
      "将此选项卡中的所有设置恢复为默认值", "Tutte le impostazioni di questa scheda tornano al valore predefinito",
      "تعود كل إعدادات هذا التبويب إلى قيمها الافتراضية" },
    /* 01.11.2026: сброс вкладки CONTROLS - без выбора геймпада, раскладки - на своих страницах */
    { "Every setting on this tab except Gamepad Device goes back to its default value. Button layouts have their own Restore Defaults",
      "Все настройки этой вкладки, кроме выбора геймпада, вернутся к значениям по умолчанию. У раскладок кнопок - своя кнопка «Вернуть по умолчанию»",
      "Alle Einstellungen dieser Registerkarte außer dem Gamepad-Gerät werden auf ihre Standardwerte zurückgesetzt. Tastenbelegungen haben ihr eigenes »Standard wiederherstellen«",
      "Todos los ajustes de esta pestaña, salvo el dispositivo de mando, vuelven a su valor por defecto. Los esquemas de botones tienen su propio Restaurar valores",
      "Tous les réglages de cet onglet, sauf la manette choisie, reviennent à leur valeur par défaut. Les dispositions des touches ont leur propre Rétablir par défaut",
      "Todas as configurações desta aba, exceto o controle escolhido, voltam ao valor padrão. Os modelos de botões têm o próprio Restaurar padrão",
      "このタブの設定を、使用するゲームパッド以外すべて初期値に戻します。ボタン配置はそれぞれのページの「初期設定に戻す」で戻します",
      "将此选项卡中除手柄设备外的所有设置恢复为默认值。按键方案在各自页面中单独恢复默认",
      "Tutte le impostazioni di questa scheda, tranne il gamepad scelto, tornano al valore predefinito. Gli schemi dei tasti hanno il proprio Ripristina predefiniti",
      "تعود كل إعدادات هذا التبويب إلى قيمها الافتراضية ما عدا ذراع التحكم المختارة. ولمخططات الأزرار زر استعادة الافتراضيات الخاص بها" },
    { "Every setting on this tab except Language goes back to its default value",
      "Все настройки этой вкладки, кроме языка, вернутся к значениям по умолчанию",
      "Alle Einstellungen dieser Registerkarte außer der Sprache werden auf ihre Standardwerte zurückgesetzt",
      "Todos los ajustes de esta pestaña, salvo el idioma, vuelven a su valor por defecto",
      "Tous les réglages de cet onglet, sauf la langue, reviennent à leur valeur par défaut",
      "Todas as configurações desta aba, exceto o idioma, voltam ao valor padrão",
      "言語以外のこのタブの設定をすべて初期値に戻します",
      "将此选项卡中除语言外的所有设置恢复为默认值",
      "Tutte le impostazioni di questa scheda, tranne la lingua, tornano al valore predefinito",
      "تعود كل إعدادات هذا التبويب ما عدا اللغة إلى قيمها الافتراضية" },
    { "Restored the default settings", "Настройки по умолчанию восстановлены", "Standardeinstellungen wiederhergestellt",
      "Ajustes por defecto restaurados", "Réglages par défaut rétablis", "Configurações padrão restauradas",
      "初期設定に戻しました", "已恢复默认设置", "Impostazioni predefinite ripristinate", "تمت استعادة الإعدادات الافتراضية" },
    { "Back to the default buttons of this game type: Modern in the Modern game type, Original in the Original one",
      "Вернуть кнопки по умолчанию для этого типа игры: современные - в современном, оригинальные - в оригинальном",
      "Zurück zur Standardbelegung dieser Spielart: Modern im modernen, Original im originalen Spiel",
      "Volver a los botones por defecto de este tipo de juego: moderno en el moderno, original en el original",
      "Revenir aux touches par défaut de ce type de jeu : moderne en moderne, original en original",
      "Voltar aos botões padrão deste tipo de jogo: moderno no moderno, original no original",
      "このゲームタイプの初期ボタンに戻します(モダンはモダン、オリジナルはオリジナル)",
      "恢复此游戏类型的默认按键：现代类型用现代，原版类型用原版",
      "Torna ai tasti predefiniti di questo tipo di gioco: Moderno nel tipo Moderno, Originale in quello Originale",
      "العودة إلى الأزرار الافتراضية لنمط اللعب هذا: الحديثة في النمط الحديث، والأصلية في النمط الأصلي" },
    { "Enter or click: press a new key or mouse button for this action. Shift+Enter: add one more. Delete: clear. Esc is fixed: OPTION in the world, Back in menus",
      "Enter или щелчок - нажмите новую клавишу или кнопку мыши для этого действия. Shift+Enter - добавить ещё одну. Delete - очистить. Esc закреплён: в мире - OPTION, в меню - «назад»",
      "Enter oder Klick: neue Taste oder Maustaste für diese Aktion drücken. Umschalt+Enter: eine weitere hinzufügen. Entf: leeren. Esc ist fest: in der Spielwelt OPTION, in Menüs Zurück",
      "Enter o clic: pulsa una nueva tecla o botón del ratón para esta acción. Mayús+Enter: añadir otra. Supr: borrar. Esc es fijo: OPTION al jugar, Atrás en los menús",
      "Entrée ou clic : appuyez sur une nouvelle touche ou un bouton de souris pour cette action. Maj+Entrée : en ajouter une. Suppr : effacer. Échap est fixe : OPTION en jeu, Retour dans les menus",
      "Enter ou clique: pressione uma nova tecla ou botão do mouse para esta ação. Shift+Enter: adicionar outra. Delete: limpar. Esc é fixo: OPTION no jogo, Voltar nos menus",
      "Enter またはクリック:この操作に割り当てる新しいキーかマウスボタンを押します。Shift+Enter:追加。Delete:消去。Esc は固定:プレイ中は OPTION、メニューでは「戻る」",
      "Enter 或单击：为此动作按下新的按键或鼠标按钮。Shift+Enter：再添加一个。Delete：清除。Esc 固定：游戏中打开 OPTION，菜单中为返回",
      "Invio o clic: premi un nuovo tasto o pulsante del mouse per questa azione. Shift+Invio: aggiungine un altro. Canc: cancella. Esc è fisso: OPTION nel gioco, Indietro nei menu",
      "Enter أو النقر: اضغط مفتاحا جديدا أو زر ماوس لهذا الإجراء. Shift+Enter: إضافة واحد آخر. Delete: مسح. Esc ثابت: OPTION أثناء اللعب، ورجوع في القوائم" },
    /* 01.11: движение - только клавиша; Fire, Switch Target, Action / Confirm, Cancel - со своей строкой и без фразы про Esc
     * (у геймпада - про стики), чтобы в две строки */
    { "Enter or click: press a new key for this action. Shift+Enter: add one more. Delete: clear. Esc is fixed: OPTION in the world, Back in menus",
      "Enter или щелчок - нажмите новую клавишу для этого действия. Shift+Enter - добавить ещё одну. Delete - очистить. Esc закреплён: в мире - OPTION, в меню - «назад»",
      "Enter oder Klick: neue Taste für diese Aktion drücken. Umschalt+Enter: eine weitere hinzufügen. Entf: leeren. Esc ist fest: in der Spielwelt OPTION, in Menüs Zurück",
      "Enter o clic: pulsa una nueva tecla para esta acción. Mayús+Enter: añadir otra. Supr: borrar. Esc es fijo: OPTION al jugar, Atrás en los menús",
      "Entrée ou clic : appuyez sur une nouvelle touche pour cette action. Maj+Entrée : en ajouter une. Suppr : effacer. Échap est fixe : OPTION en jeu, Retour dans les menus",
      "Enter ou clique: pressione uma nova tecla para esta ação. Shift+Enter: adicionar outra. Delete: limpar. Esc é fixo: OPTION no jogo, Voltar nos menus",
      "Enter またはクリック:この操作に割り当てる新しいキーを押します。Shift+Enter:追加。Delete:消去。Esc は固定:プレイ中は OPTION、メニューでは「戻る」",
      "Enter 或单击：为此动作按下新的按键。Shift+Enter：再添加一个。Delete：清除。Esc 固定：游戏中打开 OPTION，菜单中为返回",
      "Invio o clic: premi un nuovo tasto per questa azione. Shift+Invio: aggiungine un altro. Canc: cancella. Esc è fisso: OPTION nel gioco, Indietro nei menu",
      "Enter أو النقر: اضغط مفتاحا جديدا لهذا الإجراء. Shift+Enter: إضافة واحد آخر. Delete: مسح. Esc ثابت: OPTION أثناء اللعب، ورجوع في القوائم" },
    { "Enter or click: press a new key or mouse button for this action. Shift+Enter: add one more. Delete: clear. Without aiming it also opens doors and picks up items",
      "Enter или щелчок - нажмите новую клавишу или кнопку мыши для этого действия. Shift+Enter - добавить ещё одну. Delete - очистить. Без прицела тоже открывает двери и подбирает предметы",
      "Enter oder Klick: neue Taste oder Maustaste für diese Aktion drücken. Umschalt+Enter: eine weitere hinzufügen. Entf: leeren. Ohne Zielen öffnet es auch Türen und hebt Gegenstände auf",
      "Enter o clic: pulsa una nueva tecla o botón del ratón para esta acción. Mayús+Enter: añadir otra. Supr: borrar. Sin apuntar también abre puertas y recoge objetos",
      "Entrée ou clic : appuyez sur une nouvelle touche ou un bouton de souris pour cette action. Maj+Entrée : en ajouter une. Suppr : effacer. Sans viser, il ouvre aussi les portes et ramasse les objets",
      "Enter ou clique: pressione uma nova tecla ou botão do mouse para esta ação. Shift+Enter: adicionar outra. Delete: limpar. Sem mirar, também abre portas e pega itens",
      "Enter またはクリック:この操作に割り当てる新しいキーかマウスボタンを押します。Shift+Enter:追加。Delete:消去。構えていないときは、ドアを開けたりアイテムを拾ったりもします",
      "Enter 或单击：为此动作按下新的按键或鼠标按钮。Shift+Enter：再添加一个。Delete：清除。未瞄准时也可开门和拾取物品",
      "Invio o clic: premi un nuovo tasto o pulsante del mouse per questa azione. Shift+Invio: aggiungine un altro. Canc: cancella. Senza mirare apre anche le porte e raccoglie gli oggetti",
      "Enter أو النقر: اضغط مفتاحا جديدا أو زر ماوس لهذا الإجراء. Shift+Enter: إضافة واحد آخر. Delete: مسح. دون تصويب يفتح أيضا الأبواب ويلتقط الأغراض" },
    { "Enter or click: press a new key or mouse button for this action. Shift+Enter: add one more. Delete: clear. Original game type only: switches enemies while aiming",
      "Enter или щелчок - нажмите новую клавишу или кнопку мыши для этого действия. Shift+Enter - добавить ещё одну. Delete - очистить. Только в оригинальном типе игры: при прицеле переключает врага",
      "Enter oder Klick: neue Taste oder Maustaste für diese Aktion drücken. Umschalt+Enter: eine weitere hinzufügen. Entf: leeren. Nur in der originalen Spielart: wechselt beim Zielen den Gegner",
      "Enter o clic: pulsa una nueva tecla o botón del ratón para esta acción. Mayús+Enter: añadir otra. Supr: borrar. Solo en el tipo de juego original: cambia de enemigo al apuntar",
      "Entrée ou clic : appuyez sur une nouvelle touche ou un bouton de souris pour cette action. Maj+Entrée : en ajouter une. Suppr : effacer. Uniquement en type de jeu original : change d'ennemi en visant",
      "Enter ou clique: pressione uma nova tecla ou botão do mouse para esta ação. Shift+Enter: adicionar outra. Delete: limpar. Só no tipo de jogo original: troca de inimigo ao mirar",
      "Enter またはクリック:この操作に割り当てる新しいキーかマウスボタンを押します。Shift+Enter:追加。Delete:消去。オリジナルタイプのみ:構え中に狙う敵を切り替えます",
      "Enter 或单击：为此动作按下新的按键或鼠标按钮。Shift+Enter：再添加一个。Delete：清除。仅限原版类型：瞄准时切换敌人",
      "Invio o clic: premi un nuovo tasto o pulsante del mouse per questa azione. Shift+Invio: aggiungine un altro. Canc: cancella. Solo nel tipo Originale: mentre miri cambia nemico",
      "Enter أو النقر: اضغط مفتاحا جديدا أو زر ماوس لهذا الإجراء. Shift+Enter: إضافة واحد آخر. Delete: مسح. في النمط الأصلي فقط: يبدل العدو أثناء التصويب" },
    { "Enter or click: press a new key or mouse button for this action. Shift+Enter: add one more. Delete: clear. In game menus: left click confirms, the wheel moves the selection",
      "Enter или щелчок - нажмите новую клавишу или кнопку мыши для этого действия. Shift+Enter - добавить ещё одну. Delete - очистить. В меню игры: левый щелчок - подтвердить, колесо - выбор",
      "Enter oder Klick: neue Taste oder Maustaste für diese Aktion drücken. Umschalt+Enter: eine weitere hinzufügen. Entf: leeren. In Spielmenüs: Linksklick bestätigt, das Mausrad bewegt die Auswahl",
      "Enter o clic: pulsa una nueva tecla o botón del ratón para esta acción. Mayús+Enter: añadir otra. Supr: borrar. En los menús del juego: clic izquierdo confirma, la rueda mueve la selección",
      "Entrée ou clic : appuyez sur une nouvelle touche ou un bouton de souris pour cette action. Maj+Entrée : en ajouter une. Suppr : effacer. Dans les menus du jeu : clic gauche valide, la molette déplace la sélection",
      "Enter ou clique: pressione uma nova tecla ou botão do mouse para esta ação. Shift+Enter: adicionar outra. Delete: limpar. Nos menus do jogo: clique esquerdo confirma, a roda move a seleção",
      "Enter またはクリック:この操作に割り当てる新しいキーかマウスボタンを押します。Shift+Enter:追加。Delete:消去。ゲームのメニューでは、左クリックで決定、ホイールで選択",
      "Enter 或单击：为此动作按下新的按键或鼠标按钮。Shift+Enter：再添加一个。Delete：清除。游戏菜单中：左键确认，滚轮移动选项",
      "Invio o clic: premi un nuovo tasto o pulsante del mouse per questa azione. Shift+Invio: aggiungine un altro. Canc: cancella. Nei menu del gioco: clic sinistro conferma, la rotellina sposta la selezione",
      "Enter أو النقر: اضغط مفتاحا جديدا أو زر ماوس لهذا الإجراء. Shift+Enter: إضافة واحد آخر. Delete: مسح. في قوائم اللعبة: النقر الأيسر للتأكيد، والعجلة لتحريك التحديد" },
    { "Enter or click: press a new key or mouse button for this action. Shift+Enter: add one more. Delete: clear. In game menus right click also goes back",
      "Enter или щелчок - нажмите новую клавишу или кнопку мыши для этого действия. Shift+Enter - добавить ещё одну. Delete - очистить. В меню игры правый щелчок - тоже назад",
      "Enter oder Klick: neue Taste oder Maustaste für diese Aktion drücken. Umschalt+Enter: eine weitere hinzufügen. Entf: leeren. In Spielmenüs geht auch Rechtsklick zurück",
      "Enter o clic: pulsa una nueva tecla o botón del ratón para esta acción. Mayús+Enter: añadir otra. Supr: borrar. En los menús del juego, el clic derecho también vuelve atrás",
      "Entrée ou clic : appuyez sur une nouvelle touche ou un bouton de souris pour cette action. Maj+Entrée : en ajouter une. Suppr : effacer. Dans les menus du jeu, le clic droit revient aussi en arrière",
      "Enter ou clique: pressione uma nova tecla ou botão do mouse para esta ação. Shift+Enter: adicionar outra. Delete: limpar. Nos menus do jogo, o clique direito também volta",
      "Enter またはクリック:この操作に割り当てる新しいキーかマウスボタンを押します。Shift+Enter:追加。Delete:消去。ゲームのメニューでは右クリックでも戻ります",
      "Enter 或单击：为此动作按下新的按键或鼠标按钮。Shift+Enter：再添加一个。Delete：清除。游戏菜单中右键也可返回",
      "Invio o clic: premi un nuovo tasto o pulsante del mouse per questa azione. Shift+Invio: aggiungine un altro. Canc: cancella. Nei menu del gioco anche il clic destro torna indietro",
      "Enter أو النقر: اضغط مفتاحا جديدا أو زر ماوس لهذا الإجراء. Shift+Enter: إضافة واحد آخر. Delete: مسح. في قوائم اللعبة يعود النقر الأيمن أيضا للخلف" },
    { "Press a new button for this action, add one more or clear it - see the buttons below. The left stick always moves Regina, the right one turns the camera in the Modern game type",
      "Нажмите новую кнопку для этого действия, добавьте ещё одну или очистите - кнопки внизу. Левый стик всегда двигает Регину, правый поворачивает камеру в современном типе игры",
      "Neue Taste für diese Aktion drücken, eine weitere hinzufügen oder leeren - siehe Tasten unten. Der linke Stick bewegt Regina immer, der rechte dreht in der modernen Spielart die Kamera",
      "Pulsa un botón nuevo para esta acción, añade otro o bórralo: mira los botones abajo. El stick izquierdo siempre mueve a Regina y el derecho gira la cámara en el tipo de juego moderno",
      "Appuyez sur un nouveau bouton pour cette action, ajoutez-en un ou effacez - voir les boutons en bas. Le stick gauche déplace toujours Regina, le droit tourne la caméra en type de jeu moderne",
      "Pressione um novo botão para esta ação, adicione outro ou limpe - veja os botões abaixo. O analógico esquerdo sempre move Regina, o direito gira a câmera no tipo de jogo moderno",
      "この操作に新しいボタンを割り当て、追加、または消去します(下のボタン参照)。左スティックは常に移動、右スティックはモダンタイプでカメラです",
      "为此动作按下新按钮、再添加一个或清除（见下方按钮）。左摇杆始终用于移动，现代类型中右摇杆转动镜头",
      "Premi un nuovo pulsante per questa azione, aggiungine un altro o cancellalo: vedi i pulsanti qui sotto. Lo stick sinistro muove sempre Regina, il destro ruota la telecamera nel tipo Moderno",
      "اضغط زرا جديدا لهذا الإجراء، أو أضف زرا آخر أو امسحه - انظر الأزرار أدناه. العصا اليسرى تحرك ريجينا دائما، واليمنى تدير الكاميرا في النمط الحديث" },
    /* 01.11: Fire, Switch Target геймпада - со своей строкой */
    { "Press a new button for this action, add one more or clear it - see the buttons below. Without aiming it also opens doors and picks up items",
      "Нажмите новую кнопку для этого действия, добавьте ещё одну или очистите - кнопки внизу. Без прицела тоже открывает двери и подбирает предметы",
      "Neue Taste für diese Aktion drücken, eine weitere hinzufügen oder leeren - siehe Tasten unten. Ohne Zielen öffnet es auch Türen und hebt Gegenstände auf",
      "Pulsa un botón nuevo para esta acción, añade otro o bórralo: mira los botones abajo. Sin apuntar también abre puertas y recoge objetos",
      "Appuyez sur un nouveau bouton pour cette action, ajoutez-en un ou effacez - voir les boutons en bas. Sans viser, il ouvre aussi les portes et ramasse les objets",
      "Pressione um novo botão para esta ação, adicione outro ou limpe - veja os botões abaixo. Sem mirar, também abre portas e pega itens",
      "この操作に新しいボタンを割り当て、追加、または消去します(下のボタン参照)。構えていないときは、ドアを開けたりアイテムを拾ったりもします",
      "为此动作按下新按钮、再添加一个或清除（见下方按钮）。未瞄准时也可开门和拾取物品",
      "Premi un nuovo pulsante per questa azione, aggiungine un altro o cancellalo: vedi i pulsanti qui sotto. Senza mirare apre anche le porte e raccoglie gli oggetti",
      "اضغط زرا جديدا لهذا الإجراء، أو أضف زرا آخر أو امسحه - انظر الأزرار أدناه. دون تصويب يفتح أيضا الأبواب ويلتقط الأغراض" },
    { "Press a new button for this action, add one more or clear it - see the buttons below. Original game type only: switches enemies while aiming",
      "Нажмите новую кнопку для этого действия, добавьте ещё одну или очистите - кнопки внизу. Только в оригинальном типе игры: при прицеле переключает врага",
      "Neue Taste für diese Aktion drücken, eine weitere hinzufügen oder leeren - siehe Tasten unten. Nur in der originalen Spielart: wechselt beim Zielen den Gegner",
      "Pulsa un botón nuevo para esta acción, añade otro o bórralo: mira los botones abajo. Solo en el tipo de juego original: cambia de enemigo al apuntar",
      "Appuyez sur un nouveau bouton pour cette action, ajoutez-en un ou effacez - voir les boutons en bas. Uniquement en type de jeu original : change d'ennemi en visant",
      "Pressione um novo botão para esta ação, adicione outro ou limpe - veja os botões abaixo. Só no tipo de jogo original: troca de inimigo ao mirar",
      "この操作に新しいボタンを割り当て、追加、または消去します(下のボタン参照)。オリジナルタイプのみ:構え中に狙う敵を切り替えます",
      "为此动作按下新按钮、再添加一个或清除（见下方按钮）。仅限原版类型：瞄准时切换敌人",
      "Premi un nuovo pulsante per questa azione, aggiungine un altro o cancellalo: vedi i pulsanti qui sotto. Solo nel tipo Originale: mentre miri cambia nemico",
      "اضغط زرا جديدا لهذا الإجراء، أو أضف زرا آخر أو امسحه - انظر الأزرار أدناه. في النمط الأصلي فقط: يبدل العدو أثناء التصويب" },
    /* значения: подписи клавиш (английские, кроме мыши и пробела), «нажмите…», «не назначено» */
    { "Space", "Пробел", "Leertaste", "Espacio", "Espace", "Espaço", "スペース", "空格", "Spazio", "مسافة" },
    { "LMB", "ЛКМ", "LMT", "Clic izdo.", "Clic gauche", "Botão esq.", "左クリック", "鼠标左键", "Clic sx", "الزر الأيسر" },
    { "RMB", "ПКМ", "RMT", "Clic dcho.", "Clic droit", "Botão dir.", "右クリック", "鼠标右键", "Clic dx", "الزر الأيمن" },
    { "MMB", "СКМ", "MMT", "Clic central", "Clic milieu", "Botão do meio", "中クリック", "鼠标中键", "Clic centrale",
      "الزر الأوسط" },
    { "Mouse 4", "Мышь 4", "Maus 4", "Ratón 4", "Souris 4", "Mouse 4", "マウス4", "鼠标4", "Mouse 4", "Mouse 4" },
    { "Mouse 5", "Мышь 5", "Maus 5", "Ratón 5", "Souris 5", "Mouse 5", "マウス5", "鼠标5", "Mouse 5", "Mouse 5" },
    /* 10.10: современный рендер не поднялся (main.cpp dc_renderer_fail_notice; два %s - причина и видеокарта) */
    { "The modern graphics could not start on this computer: %s.\n\nThe game will run with the original PlayStation graphics, without the 3D rooms. Updating the graphics card driver usually fixes this.\n\nGraphics card: %s",
      "Современная графика не запустилась на этом компьютере: %s.\n\nИгра пойдёт с оригинальной графикой PlayStation, без трёхмерных комнат. Обычно помогает обновить драйвер видеокарты.\n\nВидеокарта: %s",
      "Die moderne Grafik konnte auf diesem Computer nicht starten: %s.\n\nDas Spiel läuft mit der originalen PlayStation-Grafik, ohne die 3D-Räume. Meist hilft ein aktueller Grafiktreiber.\n\nGrafikkarte: %s",
      "Los gráficos modernos no pudieron iniciarse en este equipo: %s.\n\nEl juego funcionará con los gráficos originales de PlayStation, sin las salas en 3D. Actualizar el controlador de la tarjeta gráfica suele solucionarlo.\n\nTarjeta gráfica: %s",
      "Les graphismes modernes n'ont pas pu démarrer sur cet ordinateur : %s.\n\nLe jeu tournera avec les graphismes PlayStation d'origine, sans les salles en 3D. Mettre à jour le pilote de la carte graphique règle généralement le problème.\n\nCarte graphique : %s",
      "Os gráficos modernos não puderam iniciar neste computador: %s.\n\nO jogo vai rodar com os gráficos originais do PlayStation, sem as salas em 3D. Atualizar o driver da placa de vídeo costuma resolver.\n\nPlaca de vídeo: %s",
      "このPCでは最新のグラフィックを起動できませんでした: %s。\n\nゲームは3Dの部屋なしで、オリジナルのPlayStationのグラフィックで動作します。グラフィックドライバーを更新すると直ることが多いです。\n\nグラフィックカード: %s",
      "无法在这台电脑上启动现代画面：%s。\n\n游戏将以原版 PlayStation 画面运行，没有 3D 房间。更新显卡驱动通常可以解决。\n\n显卡：%s",
      "La grafica moderna non è riuscita ad avviarsi su questo computer: %s.\n\nIl gioco funzionerà con la grafica originale della PlayStation, senza le stanze in 3D. Di solito si risolve aggiornando il driver della scheda video.\n\nScheda video: %s",
      "تعذر تشغيل الرسومات الحديثة على هذا الحاسوب: %s.\n\nستعمل اللعبة برسومات PlayStation الأصلية، دون الغرف ثلاثية الأبعاد. عادة ما يحل تحديث برنامج تشغيل بطاقة الرسومات هذه المشكلة.\n\nبطاقة الرسومات: %s" },
    /* 18.10.2026: видеокарта потеряна посреди игры (ptvk_lost, main.cpp dc_gpu_lost_notice) */
    { "The graphics card driver stopped responding and was reset.\n\nThe modern graphics stay off until the game is restarted. Make a quicksave, restart the game and load it.",
      "Драйвер видеокарты перестал отвечать и был перезапущен.\n\nСовременная графика выключена до перезапуска игры. Сделайте быстрое сохранение, перезапустите игру и загрузите его.",
      "Der Grafiktreiber reagierte nicht mehr und wurde neu gestartet.\n\nDie moderne Grafik bleibt bis zum Neustart des Spiels aus. Erstelle einen Schnellspeicherstand, starte das Spiel neu und lade ihn.",
      "El controlador de la tarjeta gráfica dejó de responder y se reinició.\n\nLos gráficos modernos seguirán desactivados hasta reiniciar el juego. Haz un guardado rápido, reinicia el juego y cárgalo.",
      "Le pilote de la carte graphique a cessé de répondre et a été redémarré.\n\nLes graphismes modernes restent désactivés jusqu'au redémarrage du jeu. Faites une sauvegarde rapide, redémarrez le jeu et chargez-la.",
      "O driver da placa de vídeo parou de responder e foi reiniciado.\n\nOs gráficos modernos ficam desligados até o jogo ser reiniciado. Faça um salvamento rápido, reinicie o jogo e carregue-o.",
      "グラフィックドライバーが応答しなくなり、再起動されました。\n\nゲームを再起動するまで最新のグラフィックはオフのままです。クイックセーブしてからゲームを再起動し、ロードしてください。",
      "显卡驱动停止响应并已重新启动。\n\n在重新启动游戏之前，现代画面将保持关闭。请快速存档，然后重新启动游戏并读取存档。",
      "Il driver della scheda video ha smesso di rispondere ed è stato reimpostato.\n\nLa grafica moderna resterà disattivata finché non riavvii il gioco. Fai un salvataggio rapido, riavvia il gioco e caricalo.",
      "توقف برنامج تشغيل بطاقة الرسومات عن الاستجابة وأعيد ضبطه.\n\nستبقى الرسومات الحديثة متوقفة حتى إعادة تشغيل اللعبة. قم بحفظ سريع، ثم أعد تشغيل اللعبة وحمله." },
    /* 10.10: колесо мыши - вход назначений */
    { "Wheel Up", "Колесо вверх", "Mausrad hoch", "Rueda arriba", "Molette haut", "Roda p/ cima", "ホイール上", "滚轮向上",
      "Rotella su", "العجلة لأعلى" },
    { "Wheel Down", "Колесо вниз", "Mausrad runter", "Rueda abajo", "Molette bas", "Roda p/ baixo", "ホイール下", "滚轮向下",
      "Rotella giù", "العجلة لأسفل" },
    { "Touchpad", "Тачпад", "Touchpad", "Panel táctil", "Pavé tactile", "Touchpad", "タッチパッド", "触摸板", "Touchpad",
      "لوحة اللمس" },
    { "Not assigned", "Не назначено", "Nicht belegt", "Sin asignar", "Non attribué", "Não atribuído", "未割り当て", "未分配",
      "Non assegnato", "غير معين" },
    { "Press a key", "Нажмите клавишу", "Taste drücken", "Pulsa una tecla", "Appuyez sur une touche", "Pressione uma tecla",
      "キーを押す", "按下按键", "Premi un tasto", "اضغط مفتاحا" },
    { "Press a button", "Нажмите кнопку", "Taste drücken", "Pulsa un botón", "Appuyez sur un bouton", "Pressione um botão",
      "ボタンを押す", "按下按钮", "Premi un pulsante", "اضغط زرا" },
    /* сообщения */
    { "Press a key or a mouse button - Esc to cancel", "Нажмите клавишу или кнопку мыши - Esc отмена",
      "Taste oder Maustaste drücken - Esc bricht ab", "Pulsa una tecla o un botón del ratón - Esc cancela",
      "Appuyez sur une touche ou un bouton de souris - Échap annule", "Pressione uma tecla ou botão do mouse - Esc cancela",
      "キーかマウスボタンを押してください - Esc で取消", "请按下按键或鼠标按钮 - Esc 取消",
      "Premi un tasto o un pulsante del mouse - Esc per annullare", "اضغط مفتاحا أو زر ماوس - Esc للإلغاء" },
    /* 01.11: ожидание клавиши на строках движения - мышь там не назначается */
    { "Press a key - Esc to cancel",
      "Нажмите клавишу - Esc отмена",
      "Taste drücken - Esc bricht ab",
      "Pulsa una tecla - Esc cancela",
      "Appuyez sur une touche - Échap annule",
      "Pressione uma tecla - Esc cancela",
      "キーを押してください - Esc で取消",
      "请按下按键 - Esc 取消",
      "Premi un tasto - Esc per annullare",
      "اضغط مفتاحا - Esc للإلغاء" },
    { "Press a gamepad button - wait 5 s to cancel", "Нажмите кнопку геймпада - отмена через 5 с",
      "Gamepad-Taste drücken - Abbruch nach 5 s", "Pulsa un botón del mando - se cancela en 5 s",
      "Appuyez sur un bouton de la manette - annulation après 5 s", "Pressione um botão do controle - cancela em 5 s",
      "ゲームパッドのボタンを押してください - 5秒で取消", "请按下手柄按钮 - 5 秒后取消",
      "Premi un pulsante del controller - attendi 5 s per annullare",
      "اضغط زرا في وحدة التحكم - انتظر 5 ثوان للإلغاء" },
    { "Unchanged", "Без изменений", "Unverändert", "Sin cambios", "Inchangé", "Sem alterações", "変更なし", "未更改",
      "Invariato", "بلا تغيير" },
    { "This key cannot be assigned", "Эту клавишу назначить нельзя", "Diese Taste kann nicht belegt werden",
      "Esta tecla no se puede asignar", "Cette touche ne peut pas être attribuée", "Esta tecla não pode ser atribuída",
      "このキーは割り当てられません", "无法分配此按键", "Questo tasto non si può assegnare", "لا يمكن تعيين هذا المفتاح" },
    { "Assigned", "Назначено", "Belegt", "Asignado", "Attribué", "Atribuído", "割り当てました", "已分配", "Assegnato",
      "تم التعيين" },
    { "Assigned - taken from another action", "Назначено - снято с другого действия", "Belegt - von einer anderen Aktion entfernt",
      "Asignado - quitado de otra acción", "Attribué - retiré d'une autre action", "Atribuído - removido de outra ação",
      "割り当てました(他の操作から外しました)", "已分配 - 已从其他动作移除", "Assegnato - tolto da un'altra azione",
      "تم التعيين - أخذ من إجراء آخر" },
    { "Cleared", "Очищено", "Geleert", "Borrado", "Effacé", "Limpo", "消去しました", "已清除", "Cancellato", "تم المسح" },
    { "Restored the default buttons", "Кнопки по умолчанию восстановлены", "Standardbelegung wiederhergestellt",
      "Botones por defecto restaurados", "Touches par défaut rétablies", "Botões padrão restaurados", "初期ボタンに戻しました",
      "已恢复默认按键", "Tasti predefiniti ripristinati", "تمت استعادة الأزرار الافتراضية" },
    /* 04.10 (6): выбор геймпада («геймпады у людей разные… выбор устройства, если их подключено 2») */
    { "Gamepad Device", "Устройство геймпада", "Gamepad-Gerät", "Mando en uso", "Manette utilisée", "Controle em uso",
      "使用するゲームパッド", "使用的手柄", "Controller in uso", "وحدة التحكم المستخدمة" },
    { "Which gamepad to use when several are connected. Auto: the first one connected. The choice is remembered and comes back when the gamepad is plugged in again",
      "Какой геймпад использовать, если подключено несколько. Авто - первый подключённый. Выбор запоминается и вернётся, когда геймпад подключат снова",
      "Welches Gamepad genutzt wird, wenn mehrere angeschlossen sind. Auto: das zuerst angeschlossene. Die Wahl bleibt gespeichert und gilt wieder, sobald das Gamepad erneut angeschlossen wird",
      "Qué mando usar si hay varios conectados. Automático: el primero conectado. La elección se recuerda y vuelve cuando el mando se conecta de nuevo",
      "Quelle manette utiliser quand plusieurs sont branchées. Auto : la première branchée. Le choix est mémorisé et revient quand la manette est rebranchée",
      "Qual controle usar quando há vários conectados. Automático: o primeiro conectado. A escolha é lembrada e volta quando o controle é conectado de novo",
      "複数接続されているときに使うゲームパッド。自動:最初に接続されたもの。選択は記憶され、再接続時にも有効です",
      "连接多个手柄时使用哪一个。自动：最先连接的手柄。选择会被记住，再次连接该手柄时恢复",
      "Quale controller usare se ne sono collegati diversi. Automatico: il primo collegato. La scelta viene ricordata e torna quando il controller viene ricollegato",
      "أي وحدة تحكم تستخدم عند توصيل عدة وحدات. تلقائي: أول وحدة موصلة. يحفظ الاختيار ويعود عند توصيل وحدة التحكم مجددا" },
    { "Auto", "Авто", "Auto", "Automático", "Auto", "Automático", "自動", "自动", "Automatico", "تلقائي" },
    { "Virtual Gamepad", "Виртуальный геймпад", "Virtuelles Gamepad", "Mando virtual", "Manette virtuelle",
      "Controle virtual", "仮想ゲームパッド", "虚拟手柄", "Controller virtuale", "وحدة تحكم افتراضية" },
    /* названия моделей — как есть */
    { "Xbox 360 Controller", "Xbox 360 Controller", "Xbox 360 Controller", "Xbox 360 Controller", "Xbox 360 Controller",
      "Xbox 360 Controller", "Xbox 360 Controller", "Xbox 360 Controller", "Xbox 360 Controller",
      "Xbox 360 Controller" },
    { "Xbox Controller", "Xbox Controller", "Xbox Controller", "Xbox Controller", "Xbox Controller", "Xbox Controller",
      "Xbox Controller", "Xbox Controller", "Xbox Controller", "Xbox Controller" },
    { "PS3 Controller", "PS3 Controller", "PS3 Controller", "PS3 Controller", "PS3 Controller", "PS3 Controller",
      "PS3 Controller", "PS3 Controller", "PS3 Controller", "PS3 Controller" },
    { "PS4 Controller", "PS4 Controller", "PS4 Controller", "PS4 Controller", "PS4 Controller", "PS4 Controller",
      "PS4 Controller", "PS4 Controller", "PS4 Controller", "PS4 Controller" },
    { "PS5 Controller", "PS5 Controller", "PS5 Controller", "PS5 Controller", "PS5 Controller", "PS5 Controller",
      "PS5 Controller", "PS5 Controller", "PS5 Controller", "PS5 Controller" },
    { "Switch Pro Controller", "Switch Pro Controller", "Switch Pro Controller", "Switch Pro Controller",
      "Switch Pro Controller", "Switch Pro Controller", "Switch Pro Controller", "Switch Pro Controller",
      "Switch Pro Controller", "Switch Pro Controller" },
    { "Joy-Con", "Joy-Con", "Joy-Con", "Joy-Con", "Joy-Con", "Joy-Con", "Joy-Con", "Joy-Con", "Joy-Con", "Joy-Con" },
    { "Luna Controller", "Luna Controller", "Luna Controller", "Luna Controller", "Luna Controller", "Luna Controller",
      "Luna Controller", "Luna Controller", "Luna Controller", "Luna Controller" },
    { "Stadia Controller", "Stadia Controller", "Stadia Controller", "Stadia Controller", "Stadia Controller",
      "Stadia Controller", "Stadia Controller", "Stadia Controller", "Stadia Controller", "Stadia Controller" },
    { "Shield Controller", "Shield Controller", "Shield Controller", "Shield Controller", "Shield Controller",
      "Shield Controller", "Shield Controller", "Shield Controller", "Shield Controller", "Shield Controller" },
    /* 14.12.2026: the fork's rows of CONTROLS and CAMERA (main.cpp: Vibration Strength, Stick Aim Assist, Shot Kick) */
    { "Stick Aim Assist", "Помощь прицеливанию стиком", "Zielhilfe für den Stick", "Asistencia de apuntado con stick", "Aide à la visée au stick",
      "Assistência de mira no analógico", "スティックのエイムアシスト", "摇杆瞄准辅助", "Assistenza mira con levetta", "مساعدة التصويب بالعصا" },
    { "While the crosshair is on a creature the aim stick turns this much slower", "Пока перекрестие на существе, стик прицеливания поворачивает настолько медленнее", "Solange das Fadenkreuz auf einer Kreatur liegt, dreht der Ziel-Stick um so viel langsamer", "Mientras la mira está sobre una criatura, el stick de apuntado gira así de más lento", "Tant que le réticule est sur une créature, le stick de visée tourne d'autant plus lentement",
      "Enquanto a mira está sobre uma criatura, o analógico de mira gira tanto mais devagar", "照準がクリーチャーに重なっている間、照準スティックの回転がこの割合だけ遅くなります", "准星停在生物身上时，瞄准摇杆的转动按此比例变慢", "Mentre il mirino è su una creatura, la levetta di mira gira di tanto più lentamente", "عندما تكون علامة التصويب على مخلوق تدور عصا التصويب أبطأ بهذا القدر" },
    { "Vibration Strength", "Сила вибрации", "Vibrationsstärke", "Intensidad de vibración", "Intensité des vibrations",
      "Intensidade da vibração", "振動の強さ", "振动强度", "Intensità della vibrazione", "قوة الاهتزاز" },
    { "How strongly the pad vibrates when the game shakes it (0 % - off)", "Насколько сильно вибрирует геймпад, когда игра его встряхивает (0 % - выкл.)", "Wie stark das Gamepad vibriert, wenn das Spiel es rüttelt (0 % - aus)", "Con qué fuerza vibra el mando cuando el juego lo sacude (0 % - desactivado)", "La force des vibrations de la manette quand le jeu la secoue (0 % - désactivé)",
      "A força com que o comando vibra quando o jogo o sacode (0 % - desligado)", "ゲームがパッドを振動させるときの強さ（0 % - オフ）", "游戏震动手柄时的震动强度（0 % - 关闭）", "Quanto forte vibra il controller quando il gioco lo scuote (0 % - disattivato)", "مدى قوة اهتزاز وحدة التحكم عندما تهزها اللعبة (0 % - إيقاف)" },
    { "Shot Kick", "Отдача камеры", "Kamerarückstoß", "Retroceso de cámara", "Recul de la caméra",
      "Recuo da câmera", "射撃時のカメラの跳ね", "射击镜头后坐", "Rinculo della telecamera", "ارتداد الكاميرا" },
    { "How far the camera jumps up with each shot (0 % - off)", "Насколько камера подскакивает вверх при каждом выстреле (0 % - выкл.)", "Wie weit die Kamera bei jedem Schuss nach oben springt (0 % - aus)", "Cuánto salta la cámara hacia arriba con cada disparo (0 % - desactivado)", "De combien la caméra sursaute vers le haut à chaque tir (0 % - désactivé)",
      "Quanto a câmera salta para cima a cada tiro (0 % - desligado)", "射撃のたびにカメラが上に跳ねる大きさ（0 % - オフ）", "每次射击时镜头向上跳动的幅度（0 % - 关闭）", "Quanto salta in alto la telecamera a ogni colpo (0 % - disattivato)", "مقدار قفز الكاميرا إلى الأعلى مع كل طلقة (0 % - إيقاف)" },
    /* 01.12.2026: the settings of the mod's renderer (s_mine_* below; on the tabs since 13.12.2026). 14.12.2026: their
     * strings are baked into the menu atlas from here (mod/tools/menu_atlas_ext.py, list menu_atlas_fork.txt) */
    { "TEXTURES & PICTURE", "ТЕКСТУРЫ И КАРТИНКА", "TEXTUREN & BILD", "TEXTURAS E IMAGEN", "TEXTURES ET IMAGE",
      "TEXTURAS E IMAGEM", "テクスチャと映像", "纹理与画质", "TEXTURE E IMMAGINE", "الخامات والصورة" },
    { "Game Textures", "Текстуры игры", "Spieltexturen", "Texturas del juego", "Textures du jeu", "Texturas do jogo",
      "ゲームのテクスチャ", "游戏纹理", "Texture del gioco", "خامات اللعبة" },
    { "Smooth Textures", "Сглаживание текстур", "Glatte Texturen", "Texturas suavizadas", "Textures lissées",
      "Texturas suavizadas", "テクスチャのスムージング", "纹理平滑", "Texture levigate", "تنعيم الخامات" },
    { "The game's textures are filtered smoothly, without seams between neighbours. Off: the original sharp texels",
      "Текстуры игры фильтруются плавно, без швов между соседями. Выкл - исходные чёткие тексели",
      "Die Texturen des Spiels werden weich gefiltert, ohne Nähte zwischen Nachbarn. Aus: die ursprünglichen scharfen Texel",
      "Las texturas del juego se filtran con suavidad, sin costuras entre vecinas. No: los téxeles nítidos originales",
      "Les textures du jeu sont filtrées en douceur, sans coutures entre voisines. Non : les texels nets d'origine",
      "As texturas do jogo são filtradas suavemente, sem emendas entre vizinhas. Não: os texels nítidos originais",
      "ゲームのテクスチャを継ぎ目なく滑らかに補間します。オフ:元のくっきりしたテクセル",
      "平滑过滤游戏纹理，相邻纹理之间没有接缝。关：原始清晰的纹素",
      "Le texture del gioco vengono filtrate in modo morbido, senza giunture tra vicine. No: i texel nitidi originali",
      "تُرشَّح خامات اللعبة بنعومة دون فواصل بين المتجاورات. إيقاف: البكسلات الحادة الأصلية" },
    { "Texture Crispness", "Чёткость текстур", "Texturschärfe", "Nitidez de texturas", "Netteté des textures",
      "Nitidez das texturas", "テクスチャのくっきり度", "纹理清晰度", "Nitidezza texture", "حدة الخامات" },
    { "How crisp the smooth textures are: 0% soft, 100% crisp",
      "Насколько чёткие сглаженные текстуры: 0% - мягкие, 100% - чёткие",
      "Wie scharf die geglätteten Texturen sind: 0% weich, 100% scharf",
      "Nitidez de las texturas suavizadas: 0% suave, 100% nítida",
      "Netteté des textures lissées : 0% douces, 100% nettes",
      "Nitidez das texturas suavizadas: 0% suave, 100% nítida",
      "スムージングしたテクスチャのくっきり度。0%:やわらか、100%:くっきり",
      "平滑纹理的清晰程度：0% 柔和，100% 清晰",
      "Quanto sono nitide le texture levigate: 0% morbide, 100% nitide",
      "مدى حدة الخامات المنعّمة: 0% ناعمة، 100% حادة" },
    { "Steady Distant Textures", "Стабильные дальние текстуры", "Ruhige ferne Texturen", "Texturas lejanas estables",
      "Textures lointaines stables", "Texturas distantes estáveis", "遠景テクスチャのちらつき防止", "远处纹理稳定",
      "Texture lontane stabili", "ثبات الخامات البعيدة" },
    { "Several samples along slanted floors and far walls, so they do not shimmer when the camera moves",
      "Несколько выборок вдоль наклонного пола и дальних стен - они не мерцают, когда движется камера",
      "Mehrere Abtastungen entlang schräger Böden und ferner Wände, damit sie bei Kamerabewegung nicht flimmern",
      "Varias muestras a lo largo de suelos inclinados y paredes lejanas, para que no parpadeen al mover la cámara",
      "Plusieurs échantillons le long des sols en biais et des murs lointains, pour qu'ils ne scintillent pas quand la caméra bouge",
      "Várias amostras ao longo de pisos inclinados e paredes distantes, para que não cintilem quando a câmera se move",
      "斜めの床や遠くの壁に沿って複数回サンプリングし、カメラ移動時のちらつきを防ぎます",
      "沿倾斜地面和远处墙壁多次采样，镜头移动时不再闪烁",
      "Più campioni lungo pavimenti inclinati e pareti lontane, così non tremolano quando la telecamera si muove",
      "عدة عينات على امتداد الأرضيات المائلة والجدران البعيدة كي لا تومض عند تحرك الكاميرا" },
    { "Screens and Videos", "Экраны и ролики", "Bildschirme und Videos", "Pantallas y vídeos", "Écrans et vidéos",
      "Telas e vídeos", "画面とムービー", "画面与视频", "Schermate e video", "الشاشات والفيديو" },
    { "Smooth Screens and Videos", "Сглаживание экранов и роликов", "Glatte Bildschirme und Videos",
      "Pantallas y vídeos suavizados", "Écrans et vidéos lissés", "Telas e vídeos suavizados", "画面とムービーのスムージング",
      "画面与视频平滑", "Schermate e video levigati", "تنعيم الشاشات والفيديو" },
    { "The title, menus, pictures and videos are filtered smoothly. Off: pixel by pixel, as before",
      "Титульный экран, меню, картинки и ролики фильтруются плавно. Выкл - по пикселям, как раньше",
      "Titelbild, Menüs, Bilder und Videos werden weich gefiltert. Aus: Pixel für Pixel wie bisher",
      "La pantalla de título, los menús, las imágenes y los vídeos se filtran con suavidad. No: píxel a píxel, como antes",
      "L'écran titre, les menus, les images et les vidéos sont filtrés en douceur. Non : pixel par pixel, comme avant",
      "A tela de título, os menus, as imagens e os vídeos são filtrados suavemente. Não: pixel a pixel, como antes",
      "タイトル、メニュー、画像、ムービーを滑らかに補間します。オフ:以前どおりピクセル単位",
      "平滑过滤标题、菜单、图片和视频。关：与之前一样逐像素显示",
      "Titolo, menu, immagini e video vengono filtrati in modo morbido. No: pixel per pixel, come prima",
      "تُرشَّح شاشة العنوان والقوائم والصور والفيديو بنعومة. إيقاف: بكسلًا ببكسل كما في السابق" },
    { "Screen Crispness", "Чёткость экранов", "Bildschirmschärfe", "Nitidez de pantallas", "Netteté des écrans",
      "Nitidez das telas", "画面のくっきり度", "画面清晰度", "Nitidezza schermate", "حدة الشاشات" },
    { "How crisp the smooth screens and videos are: 0% soft, 100% crisp",
      "Насколько чёткие сглаженные экраны и ролики: 0% - мягкие, 100% - чёткие",
      "Wie scharf die geglätteten Bildschirme und Videos sind: 0% weich, 100% scharf",
      "Nitidez de las pantallas y vídeos suavizados: 0% suave, 100% nítida",
      "Netteté des écrans et vidéos lissés : 0% doux, 100% nets",
      "Nitidez das telas e vídeos suavizados: 0% suave, 100% nítida",
      "スムージングした画面とムービーのくっきり度。0%:やわらか、100%:くっきり",
      "平滑画面和视频的清晰程度：0% 柔和，100% 清晰",
      "Quanto sono nitidi schermate e video levigati: 0% morbidi, 100% nitidi",
      "مدى حدة الشاشات والفيديو المنعّمة: 0% ناعمة، 100% حادة" },
    { "Picture", "Картинка", "Bild", "Imagen", "Image", "Imagem", "映像", "画质", "Immagine", "الصورة" },
    { "Sharpening", "Резкость", "Nachschärfen", "Enfoque", "Accentuation", "Nitidez", "シャープネス", "锐化", "Nitidezza",
      "زيادة الحدة" },
    { "Contrast adaptive sharpening of the 3D picture; the interface and text stay as they are",
      "Адаптивная по контрасту резкость 3D-картинки; интерфейс и текст не меняются",
      "Kontrastadaptives Nachschärfen des 3D-Bildes; Oberfläche und Text bleiben unverändert",
      "Enfoque adaptativo al contraste de la imagen 3D; la interfaz y el texto no cambian",
      "Accentuation adaptative au contraste de l'image 3D ; l'interface et le texte restent inchangés",
      "Nitidez adaptativa ao contraste da imagem 3D; a interface e o texto ficam como estão",
      "3D映像をコントラストに応じてシャープにします。インターフェースと文字はそのまま",
      "对 3D 画面进行对比度自适应锐化；界面和文字保持不变",
      "Nitidezza adattiva al contrasto dell'immagine 3D; interfaccia e testo restano invariati",
      "زيادة حدة الصورة ثلاثية الأبعاد بحسب التباين؛ تبقى الواجهة والنصوص كما هي" },
    { "Dithering", "Дизеринг", "Dithering", "Tramado", "Tramage", "Pontilhado", "ディザリング", "抖动", "Dithering", "التنقيط" },
    { "Removes banding in dark gradients of light and shadow", "Убирает полосы в тёмных переходах света и тени",
      "Entfernt Streifen in dunklen Verläufen von Licht und Schatten", "Elimina las bandas en los degradados oscuros de luz y sombra",
      "Supprime les bandes dans les dégradés sombres de lumière et d'ombre", "Remove as faixas nos gradientes escuros de luz e sombra",
      "暗い光と影のグラデーションに出る縞を消します", "消除光影暗部渐变中的色带",
      "Elimina le bande nei gradienti scuri di luce e ombra", "يزيل الأشرطة في التدرجات الداكنة للضوء والظل" },
    { "Soft Highlights", "Мягкие блики", "Weiche Lichter", "Brillos suaves", "Reflets doux", "Brilhos suaves",
      "ソフトハイライト", "柔和高光", "Luci morbide", "إضاءات ناعمة" },
    { "Flashes, the moon and glowing panels roll off softly instead of burning a surface white",
      "Вспышки, луна и светящиеся панели гаснут мягко, а не выжигают поверхность добела",
      "Blitze, Mond und leuchtende Paneele klingen weich aus, statt eine Fläche weiß auszubrennen",
      "Los destellos, la luna y los paneles luminosos se atenúan con suavidad en vez de quemar la superficie en blanco",
      "Les éclairs, la lune et les panneaux lumineux s'atténuent en douceur au lieu de brûler la surface en blanc",
      "Clarões, a lua e os painéis luminosos se atenuam suavemente em vez de estourar a superfície em branco",
      "閃光、月明かり、光るパネルが面を白く飛ばさず、なめらかに収まります",
      "闪光、月光和发光面板柔和过渡，不会把表面烧成一片白",
      "Lampi, luna e pannelli luminosi sfumano dolcemente invece di bruciare la superficie in bianco",
      "تخفت الومضات والقمر واللوحات المتوهجة بنعومة بدل أن تحرق السطح إلى الأبيض" },
    { "Shade Room Light Only", "Затенение только света комнаты", "Nur Raumlicht abschatten", "Sombrear solo la luz de la sala",
      "Ombrer seulement la lumière de la pièce", "Sombrear só a luz da sala", "部屋の光だけを遮蔽", "仅遮蔽房间光照",
      "Ombreggia solo la luce della stanza", "تظليل ضوء الغرفة فقط" },
    { "Ambient occlusion darkens only the room's own light: muzzle flashes and glowing panels stay bright",
      "Затенение углов приглушает только свет самой комнаты: вспышки выстрелов и светящиеся панели остаются яркими",
      "Die Umgebungsverdeckung dunkelt nur das eigene Licht des Raums ab: Mündungsfeuer und leuchtende Paneele bleiben hell",
      "La oclusión ambiental oscurece solo la luz propia de la sala: los fogonazos y los paneles luminosos siguen brillantes",
      "L'occlusion ambiante n'assombrit que la lumière propre de la pièce : les éclairs des tirs et les panneaux lumineux restent vifs",
      "A oclusão de ambiente escurece só a luz da própria sala: clarões de disparos e painéis luminosos continuam brilhantes",
      "環境遮蔽は部屋そのものの光だけを暗くします。銃口の閃光や光るパネルは明るいまま",
      "环境光遮蔽只压暗房间自身的光照：枪口火光和发光面板保持明亮",
      "L'occlusione ambientale scurisce solo la luce propria della stanza: vampate e pannelli luminosi restano brillanti",
      "يُعتِّم الإطباق المحيطي ضوء الغرفة نفسها فقط: تبقى ومضات الطلقات واللوحات المتوهجة ساطعة" },
    { "Textures from Mods", "Текстуры из модов", "Texturen aus Mods", "Texturas de mods", "Textures des mods",
      "Texturas de mods", "MODのテクスチャ", "模组纹理", "Texture delle mod", "خامات التعديلات" },
    { "Anisotropic Filtering", "Анизотропная фильтрация", "Anisotrope Filterung", "Filtrado anisotrópico",
      "Filtrage anisotrope", "Filtragem anisotrópica", "異方性フィルタリング", "各向异性过滤", "Filtro anisotropico",
      "الترشيح متباين الخواص" },
    { "Sharpness of HD textures from mods on slanted floors and walls. Applies after a restart",
      "Чёткость HD-текстур из модов на наклонных полах и стенах. Применится после перезапуска",
      "Schärfe der HD-Texturen aus Mods auf schrägen Böden und Wänden. Gilt nach einem Neustart",
      "Nitidez de las texturas HD de los mods en suelos y paredes inclinados. Se aplica tras reiniciar",
      "Netteté des textures HD des mods sur les sols et murs en biais. S'applique après un redémarrage",
      "Nitidez das texturas HD dos mods em pisos e paredes inclinados. Aplica-se após reiniciar",
      "斜めの床や壁でのMODのHDテクスチャの鮮明さ。再起動後に反映されます",
      "模组 HD 纹理在倾斜地面和墙壁上的清晰度。重启后生效",
      "Nitidezza delle texture HD delle mod su pavimenti e pareti inclinati. Si applica dopo un riavvio",
      "حدة خامات HD من التعديلات على الأرضيات والجدران المائلة. يُطبَّق بعد إعادة التشغيل" },
    { "Export Game Textures", "Выгрузка текстур игры", "Spieltexturen exportieren", "Exportar texturas del juego",
      "Exporter les textures du jeu", "Exportar texturas do jogo", "ゲームのテクスチャを書き出す", "导出游戏纹理",
      "Esporta texture del gioco", "تصدير خامات اللعبة" },
    { "Each texture the game draws goes to the texdump folder next to the game, with its line of index.txt",
      "Каждая текстура, которую рисует игра, попадает в папку texdump рядом с игрой вместе со строкой index.txt",
      "Jede Textur, die das Spiel zeichnet, landet mit ihrer Zeile der index.txt im Ordner texdump neben dem Spiel",
      "Cada textura que dibuja el juego va a la carpeta texdump junto al juego, con su línea de index.txt",
      "Chaque texture dessinée par le jeu va dans le dossier texdump à côté du jeu, avec sa ligne d'index.txt",
      "Cada textura que o jogo desenha vai para a pasta texdump ao lado do jogo, com sua linha do index.txt",
      "ゲームが描くテクスチャを、index.txt の行とともにゲームの隣の texdump フォルダーへ書き出します",
      "游戏绘制的每张纹理连同 index.txt 中的一行写入游戏旁边的 texdump 文件夹",
      "Ogni texture disegnata dal gioco finisce nella cartella texdump accanto al gioco, con la sua riga di index.txt",
      "تُكتب كل خامة ترسمها اللعبة في مجلد texdump بجوار اللعبة مع سطرها في index.txt" },
    /* 02.12.2026: the relief of every surface and the maps of packs */
    { "Surface Relief", "Рельеф поверхностей", "Oberflächenrelief", "Relieve de superficies", "Relief des surfaces",
      "Relevo das superfícies", "表面の凹凸", "表面浮雕", "Rilievo delle superfici", "تضاريس الأسطح" },
    { "Bumps, seams and bricks drawn from each texture catch the light of lamps, flashes and the moon. 0%: flat, as before",
      "Неровности, швы и кирпичи, взятые из самой текстуры, ловят свет ламп, вспышек и луны. 0% - плоско, как раньше",
      "Unebenheiten, Fugen und Ziegel aus jeder Textur fangen das Licht von Lampen, Blitzen und Mond ein. 0%: flach wie bisher",
      "Los relieves, juntas y ladrillos de cada textura captan la luz de lámparas, destellos y la luna. 0%: plano, como antes",
      "Les bosses, joints et briques de chaque texture captent la lumière des lampes, des éclairs et de la lune. 0% : plat, comme avant",
      "Saliências, juntas e tijolos de cada textura captam a luz de lâmpadas, clarões e da lua. 0%: plano, como antes",
      "各テクスチャから作る凹凸・目地・レンガがランプ、閃光、月の光を受けます。0%:以前どおり平ら",
      "从每张纹理生成的凹凸、缝隙和砖块会接受灯光、闪光和月光。0%：与之前一样平坦",
      "Rilievi, fughe e mattoni ricavati da ogni texture catturano la luce di lampade, lampi e luna. 0%: piatto, come prima",
      "تلتقط النتوءات والفواصل والطوب المأخوذة من كل خامة ضوء المصابيح والومضات والقمر. 0%: مسطح كما كان" },
    { "Maps from Packs", "Карты из паков", "Maps aus Paketen", "Mapas de los paquetes", "Cartes des packs", "Mapas dos pacotes",
      "パックのマップ", "资源包贴图", "Mappe dei pacchetti", "خرائط الحزم" },
    { "A picture's normal map (name_n.png) shapes its relief, its glow map (name_e.png) shines by itself",
      "Карта нормалей картинки (имя_n.png) задаёт её рельеф, карта свечения (имя_e.png) светится сама",
      "Die Normal-Map eines Bildes (name_n.png) formt sein Relief, seine Leucht-Map (name_e.png) leuchtet von selbst",
      "El mapa de normales de una imagen (nombre_n.png) da forma a su relieve; su mapa de brillo (nombre_e.png) brilla solo",
      "La carte de normales d'une image (nom_n.png) façonne son relief, sa carte de lueur (nom_e.png) brille d'elle-même",
      "O mapa de normais de uma imagem (nome_n.png) dá forma ao relevo; o mapa de brilho (nome_e.png) brilha sozinho",
      "画像の法線マップ(名前_n.png)が凹凸を形づくり、発光マップ(名前_e.png)はそれ自体が光ります",
      "图片的法线贴图(名称_n.png)决定其浮雕，发光贴图(名称_e.png)自行发光",
      "La normal map di un'immagine (nome_n.png) modella il suo rilievo, la mappa di luce (nome_e.png) brilla da sola",
      "خريطة الاتجاهات للصورة (الاسم_n.png) تشكّل تضاريسها، وخريطة التوهج (الاسم_e.png) تضيء بنفسها" },
    /* 02.12.2026: the halo around bright lights, the colour presets, film grain, vignette */
    { "Halo Around Bright Lights", "Ореол вокруг ярких огней", "Lichthof um helle Lichter", "Halo alrededor de luces brillantes",
      "Halo autour des lumières vives", "Halo ao redor de luzes fortes", "明るい光のハロー", "明亮光源光晕",
      "Alone intorno alle luci forti", "هالة حول الأضواء الساطعة" },
    { "A soft halo around lamps, screens, fire and flashes, from the brightest points of the picture. 0%: off",
      "Мягкий ореол вокруг ламп, экранов, огня и вспышек - из самых ярких точек картинки. 0% - выкл.",
      "Ein weicher Lichthof um Lampen, Bildschirme, Feuer und Blitze, aus den hellsten Punkten des Bildes. 0%: aus",
      "Un halo suave alrededor de lámparas, pantallas, fuego y destellos, a partir de los puntos más brillantes de la imagen. 0%: desactivado",
      "Un halo doux autour des lampes, des écrans, du feu et des éclairs, à partir des points les plus lumineux de l'image. 0% : désactivé",
      "Um halo suave ao redor de lâmpadas, telas, fogo e clarões, a partir dos pontos mais claros da imagem. 0%: desligado",
      "画面のいちばん明るい点から、ランプ、モニター、炎、閃光のまわりにやわらかなハローを加えます。0%:オフ",
      "根据画面最亮的点，在灯、屏幕、火焰和闪光周围加上柔和光晕。0%：关闭",
      "Un alone morbido intorno a lampade, schermi, fuoco e lampi, dai punti più luminosi dell'immagine. 0%: disattivato",
      "هالة ناعمة حول المصابيح والشاشات والنار والومضات، من أسطع نقاط الصورة. 0%: إيقاف" },
    { "Colour Preset", "Цветовой стиль", "Farbstil", "Estilo de color", "Style de couleur", "Estilo de cor", "カラースタイル",
      "色彩风格", "Stile colore", "نمط الألوان" },
    { "The colour of the 3D picture: as the game has it, or the look of a film. The interface and text stay as they are",
      "Цвет 3D-картинки: как в игре или как в кино. Интерфейс и текст не меняются",
      "Die Farbe des 3D-Bildes: wie im Spiel oder wie im Film. Oberfläche und Text bleiben unverändert",
      "El color de la imagen 3D: como en el juego o con aspecto de película. La interfaz y el texto no cambian",
      "La couleur de l'image 3D : telle que dans le jeu ou avec un aspect de film. L'interface et le texte restent inchangés",
      "A cor da imagem 3D: como no jogo ou com visual de filme. A interface e o texto ficam como estão",
      "3D映像の色合い:ゲームのまま、または映画風。インターフェースと文字はそのまま",
      "3D 画面的色彩：保持游戏原样，或呈现电影风格。界面和文字保持不变",
      "Il colore dell'immagine 3D: come nel gioco o con l'aspetto di un film. Interfaccia e testo restano invariati",
      "ألوان الصورة ثلاثية الأبعاد: كما في اللعبة أو بطابع سينمائي. تبقى الواجهة والنصوص كما هي" },
    { "As Is", "Как есть", "Original", "Original", "D'origine", "Original", "そのまま", "原样", "Originale", "كما هو" },
    { "Cinematic", "Кинематографичный", "Filmisch", "Cinematográfico", "Cinématographique", "Cinematográfico", "シネマティック",
      "电影感", "Cinematografico", "سينمائي" },
    { "Cold Horror", "Холодный ужас", "Kalter Horror", "Horror frío", "Horreur froide", "Terror frio", "冷たい恐怖", "冰冷恐怖",
      "Orrore freddo", "رعب بارد" },
    { "Warm Film", "Тёплая плёнка", "Warmer Film", "Película cálida", "Pellicule chaude", "Filme quente", "暖かいフィルム",
      "暖色胶片", "Pellicola calda", "فيلم دافئ" },
    { "Bleach Bypass", "Без отбеливания", "Bleach Bypass", "Bleach bypass", "Sans blanchiment", "Bleach bypass", "銀残し", "留银",
      "Bleach bypass", "تجاوز التبييض" },
    { "Film Grain", "Зерно плёнки", "Filmkorn", "Grano de película", "Grain de pellicule", "Granulação de filme",
      "フィルムグレイン", "胶片颗粒", "Grana della pellicola", "حبيبات الفيلم" },
    { "A light grain of film over the 3D picture. 0%: off", "Лёгкое зерно плёнки поверх 3D-картинки. 0% - выкл.",
      "Leichtes Filmkorn über dem 3D-Bild. 0%: aus", "Un leve grano de película sobre la imagen 3D. 0%: desactivado",
      "Un léger grain de pellicule sur l'image 3D. 0% : désactivé", "Uma leve granulação de filme sobre a imagem 3D. 0%: desligado",
      "3D映像に軽いフィルムの粒子を重ねます。0%:オフ", "在 3D 画面上叠加轻微的胶片颗粒。0%：关闭",
      "Una leggera grana di pellicola sull'immagine 3D. 0%: disattivato", "حبيبات فيلم خفيفة فوق الصورة ثلاثية الأبعاد. 0%: إيقاف" },
    { "Vignette", "Виньетка", "Vignette", "Viñeta", "Vignettage", "Vinheta", "周辺減光", "暗角", "Vignettatura", "تعتيم الحواف" },
    { "The corners of the picture grow darker, as through a camera lens. 0%: off",
      "Углы картинки темнее, как в объективе камеры. 0% - выкл.",
      "Die Ecken des Bildes werden dunkler, wie durch ein Kameraobjektiv. 0%: aus",
      "Las esquinas de la imagen se oscurecen, como a través de un objetivo de cámara. 0%: desactivado",
      "Les coins de l'image s'assombrissent, comme à travers un objectif. 0% : désactivé",
      "Os cantos da imagem ficam mais escuros, como através de uma lente de câmera. 0%: desligado",
      "カメラのレンズのように、画面の四隅が暗くなります。0%:オフ",
      "画面四角变暗，如同透过相机镜头。0%：关闭",
      "Gli angoli dell'immagine si scuriscono, come attraverso un obiettivo. 0%: disattivato",
      "تصبح زوايا الصورة أغمق، كما عبر عدسة الكاميرا. 0%: إيقاف" },
    /* 11.12.2026: the lens (GRAPHICS > Experimental, beside the Vignette) */
    { "Lens Distortion", "Дисторсия объектива", "Objektivverzerrung", "Distorsión de lente", "Distorsion de l'objectif",
      "Distorção da lente", "レンズ歪み", "镜头畸变", "Distorsione dell'obiettivo", "تشوه العدسة" },
    { "The 3D picture bends a little, as through a camera lens; the interface and text stay straight. 0%: off",
      "3D-картинка слегка изгибается, как в объективе камеры; интерфейс и текст остаются ровными. 0% - выкл.",
      "Das 3D-Bild wölbt sich leicht wie durch ein Kameraobjektiv; Oberfläche und Text bleiben gerade. 0%: aus",
      "La imagen 3D se curva un poco, como a través de un objetivo de cámara; la interfaz y el texto siguen rectos. 0%: desactivado",
      "L'image 3D se courbe un peu, comme à travers un objectif ; l'interface et le texte restent droits. 0% : désactivé",
      "A imagem 3D se curva um pouco, como através de uma lente de câmera; a interface e o texto ficam retos. 0%: desligado",
      "カメラのレンズを通したように3D映像がわずかに歪みます。インターフェースと文字はまっすぐのままです。0%:オフ",
      "3D 画面会像透过相机镜头一样略微弯曲；界面和文字保持平直。0%：关闭",
      "L'immagine 3D si curva un poco, come attraverso un obiettivo; l'interfaccia e il testo restano dritti. 0%: disattivato",
      "تنحني الصورة ثلاثية الأبعاد قليلاً كما عبر عدسة الكاميرا، وتبقى الواجهة والنصوص مستقيمة. 0%: إيقاف" },
    { "Chromatic Aberration", "Хроматическая аберрация", "Chromatische Aberration", "Aberración cromática",
      "Aberration chromatique", "Aberração cromática", "色収差", "色差", "Aberrazione cromatica", "الزيغ اللوني" },
    { "Towards the edges of the 3D picture its colours part a little, as in a real lens: red outwards, blue inwards. 0%: off",
      "К краям 3D-картинки цвета слегка расходятся, как в настоящем объективе: красный наружу, синий внутрь. 0% - выкл.",
      "Zu den Rändern des 3D-Bildes laufen die Farben leicht auseinander, wie bei einem echten Objektiv: Rot nach außen, Blau nach innen. 0%: aus",
      "Hacia los bordes de la imagen 3D los colores se separan un poco, como en una lente real: el rojo hacia fuera, el azul hacia dentro. 0%: desactivado",
      "Vers les bords de l'image 3D, les couleurs se séparent un peu, comme dans un vrai objectif : le rouge vers l'extérieur, le bleu vers l'intérieur. 0% : désactivé",
      "Nas bordas da imagem 3D as cores se separam um pouco, como numa lente de verdade: o vermelho para fora, o azul para dentro. 0%: desligado",
      "本物のレンズのように、3D映像の端に近づくほど色がわずかにずれます(赤は外側、青は内側へ)。0%:オフ",
      "越靠近 3D 画面边缘，颜色越会像真实镜头那样略微分离：红色向外，蓝色向内。0%：关闭",
      "Verso i bordi dell'immagine 3D i colori si separano un poco, come in un vero obiettivo: il rosso verso l'esterno, il blu verso l'interno. 0%: disattivato",
      "عند أطراف الصورة ثلاثية الأبعاد تنفصل الألوان قليلاً كما في عدسة حقيقية: الأحمر إلى الخارج والأزرق إلى الداخل. 0%: إيقاف" },
    /* 06.12.2026: the VHS filter */
    { "VHS Filter", "Фильтр VHS", "VHS-Filter", "Filtro VHS", "Filtre VHS", "Filtro VHS", "VHSフィルター", "VHS 滤镜", "Filtro VHS",
      "مرشح VHS" },
    { "The look of a videotape on an old TV: colour that bleeds, tape noise, a wavering picture. The whole picture. 0%: off",
      "Вид видеокассеты на старом телевизоре: расплывшийся цвет, шум плёнки, дрожащая картинка. На всё изображение. 0% - выкл.",
      "Der Look einer Videokassette auf einem alten Fernseher: verlaufende Farben, Bandrauschen, ein zitterndes Bild. Für das ganze Bild. 0%: aus",
      "El aspecto de una cinta de vídeo en un televisor antiguo: color corrido, ruido de cinta, imagen temblorosa. Toda la imagen. 0%: desactivado",
      "L'aspect d'une cassette vidéo sur un vieux téléviseur : couleurs qui bavent, bruit de bande, image qui tremble. Toute l'image. 0% : désactivé",
      "O visual de uma fita de vídeo numa TV antiga: cor que escorre, ruído da fita, imagem trêmula. A imagem inteira. 0%: desligado",
      "古いテレビで見るビデオテープの雰囲気:にじむ色、テープノイズ、揺れる映像。画面全体にかかります。0%:オフ",
      "老电视上播放录像带的效果：渗色、磁带噪点、画面抖动。作用于整个画面。0%：关闭",
      "L'aspetto di una videocassetta su un vecchio televisore: colori che sbavano, rumore del nastro, immagine tremolante. Tutta l'immagine. 0%: disattivato",
      "مظهر شريط فيديو على تلفاز قديم: ألوان سائلة وتشويش الشريط وصورة مهتزة. على الصورة كلها. 0%: إيقاف" },
    /* 03.12.2026: smooth outlines, close-up detail */
    { "Smooth Outlines", "Сглаживание контуров", "Glatte Konturen", "Contornos suaves", "Contours lisses", "Contornos suaves",
      "輪郭のスムージング", "平滑轮廓", "Contorni morbidi", "تنعيم الحواف" },
    { "Close up, slanted lines, letters and outlines of the game's textures and screens become slopes instead of steps",
      "Вблизи наклонные линии, буквы и контуры текстур и экранов игры становятся ровными, а не ступенчатыми",
      "Aus der Nähe werden schräge Linien, Buchstaben und Konturen der Texturen und Bildschirme des Spiels zu glatten Schrägen statt Treppen",
      "De cerca, las líneas inclinadas, letras y contornos de las texturas y pantallas del juego se vuelven rectas en vez de escalones",
      "De près, les lignes obliques, lettres et contours des textures et écrans du jeu deviennent des pentes lisses au lieu de marches",
      "De perto, linhas inclinadas, letras e contornos das texturas e telas do jogo ficam retos em vez de degraus",
      "近くで見ると、ゲームのテクスチャや画面の斜めの線・文字・輪郭が階段状ではなく滑らかな斜線になります",
      "近距离时，游戏纹理和画面中的斜线、文字和轮廓不再呈阶梯状，而是平滑的斜线",
      "Da vicino, linee oblique, lettere e contorni di texture e schermate del gioco diventano pendenze lisce invece di gradini",
      "عن قرب تصبح الخطوط المائلة والحروف والحواف في خامات اللعبة وشاشاتها منحدرات ناعمة بدل الدرجات" },
    { "Close-Up Detail", "Детали вблизи", "Details aus der Nähe", "Detalle de cerca", "Détail de près", "Detalhe de perto",
      "近距離のディテール", "近处细节", "Dettaglio da vicino", "التفاصيل عن قرب" },
    { "A fine grain of the material on surfaces close to the camera hides their blur. 0%: off",
      "Мелкое зерно материала на поверхностях рядом с камерой скрывает их размытость. 0% - выкл.",
      "Feine Materialkörnung auf Flächen nahe der Kamera verbirgt ihre Unschärfe. 0%: aus",
      "Un grano fino del material en las superficies cercanas a la cámara oculta su desenfoque. 0%: desactivado",
      "Un grain fin de matière sur les surfaces proches de la caméra masque leur flou. 0% : désactivé",
      "Uma granulação fina do material nas superfícies perto da câmera esconde o borrado. 0%: desligado",
      "カメラに近い面に素材の細かな粒子を加え、ぼやけを目立たなくします。0%:オフ",
      "在靠近镜头的表面加上细微的材质颗粒，掩盖模糊。0%：关闭",
      "Una grana fine del materiale sulle superfici vicine alla telecamera ne nasconde la sfocatura. 0%: disattivato",
      "حبيبات دقيقة للمادة على الأسطح القريبة من الكاميرا تخفي ضبابيتها. 0%: إيقاف" },
    /* 03.12.2026: contact shadows, rim light, depth haze */
    { "Characters and Depth", "Персонажи и глубина", "Figuren und Tiefe", "Personajes y profundidad", "Personnages et profondeur",
      "Personagens e profundidade", "キャラクターと奥行き", "角色与纵深", "Personaggi e profondità", "الشخصيات والعمق" },
    { "Contact Shadows", "Контактные тени", "Kontaktschatten", "Sombras de contacto", "Ombres de contact", "Sombras de contato",
      "接地影", "接触阴影", "Ombre di contatto", "ظلال التلامس" },
    { "A soft shadow under the feet of Regina and the creatures, also without the lamps' shadows. 0%: off",
      "Мягкая тень под ногами Регины и существ, даже без теней от ламп. 0% - выкл.",
      "Ein weicher Schatten unter den Füßen von Regina und den Kreaturen, auch ohne die Schatten der Lampen. 0%: aus",
      "Una sombra suave bajo los pies de Regina y las criaturas, incluso sin las sombras de las lámparas. 0%: desactivado",
      "Une ombre douce sous les pieds de Regina et des créatures, même sans les ombres des lampes. 0% : désactivé",
      "Uma sombra suave sob os pés de Regina e das criaturas, mesmo sem as sombras das lâmpadas. 0%: desligado",
      "ランプの影がなくても、レジーナや生き物の足もとにやわらかな影を落とします。0%:オフ",
      "即使没有灯光阴影，也会在 Regina 和生物的脚下加上柔和的阴影。0%：关闭",
      "Un'ombra morbida sotto i piedi di Regina e delle creature, anche senza le ombre delle lampade. 0%: disattivato",
      "ظل ناعم تحت قدمي ريجينا والمخلوقات، حتى دون ظلال المصابيح. 0%: إيقاف" },
    { "Rim Light", "Контурный свет", "Kantenlicht", "Luz de contorno", "Lumière de contour", "Luz de contorno", "リムライト",
      "轮廓光", "Luce di contorno", "إضاءة الحواف" },
    { "A thin light along the edges of Regina and the creatures, so they do not sink into dark rooms. 0%: off",
      "Тонкий свет по краям силуэта Регины и существ, чтобы они не тонули в тёмных комнатах. 0% - выкл.",
      "Ein feines Licht an den Rändern von Regina und den Kreaturen, damit sie in dunklen Räumen nicht versinken. 0%: aus",
      "Una luz fina en los bordes de Regina y las criaturas, para que no se pierdan en salas oscuras. 0%: desactivado",
      "Une fine lumière le long des contours de Regina et des créatures, pour qu'elles ne se perdent pas dans les pièces sombres. 0% : désactivé",
      "Uma luz fina nas bordas de Regina e das criaturas, para que não se percam em salas escuras. 0%: desligado",
      "レジーナや生き物の輪郭に細い光を加え、暗い部屋でも見失わないようにします。0%:オフ",
      "在 Regina 和生物的轮廓边缘加上一道细光，使其在昏暗的房间中不被淹没。0%：关闭",
      "Una luce sottile lungo i contorni di Regina e delle creature, perché non si perdano nelle stanze buie. 0%: disattivato",
      "ضوء رفيع على حواف ريجينا والمخلوقات كي لا تغيب في الغرف المظلمة. 0%: إيقاف" },
    { "Depth Haze", "Дымка глубины", "Tiefendunst", "Bruma de profundidad", "Brume de profondeur", "Névoa de profundidade",
      "奥行きのかすみ", "景深雾气", "Foschia di profondità", "ضباب العمق" },
    { "Far surfaces fade a little into the room's own light, as air does - the room gets depth. 0%: off",
      "Дальние поверхности немного уходят в собственный свет комнаты, как в воздухе, - у комнаты появляется глубина. 0% - выкл.",
      "Ferne Flächen verblassen leicht im eigenen Licht des Raums, wie durch Luft - der Raum bekommt Tiefe. 0%: aus",
      "Las superficies lejanas se funden un poco con la luz de la propia sala, como en el aire: la sala gana profundidad. 0%: desactivado",
      "Les surfaces lointaines se fondent un peu dans la lumière de la pièce, comme dans l'air : la pièce gagne en profondeur. 0% : désactivé",
      "As superfícies distantes se fundem um pouco à luz da própria sala, como no ar: a sala ganha profundidade. 0%: desligado",
      "遠くの面が空気のように部屋の光へ少し溶け込み、部屋に奥行きが生まれます。0%:オフ",
      "远处的表面会像隔着空气一样微微融入房间自身的光线，让房间更有纵深。0%：关闭",
      "Le superfici lontane sfumano un poco nella luce propria della stanza, come nell'aria: la stanza acquista profondità. 0%: disattivato",
      "تتلاشى الأسطح البعيدة قليلاً في ضوء الغرفة نفسه كما في الهواء، فتكتسب الغرفة عمقاً. 0%: إيقاف" },
    /* 09.12.2026: the room mist and the gun smoke */
    { "Mist and Smoke", "Туман и дым", "Nebel und Rauch", "Niebla y humo", "Brume et fumée", "Névoa e fumaça", "霧と煙", "雾与烟",
      "Nebbia e fumo", "الضباب والدخان" },
    { "Room Mist", "Туман в комнатах", "Raumnebel", "Niebla en las salas", "Brume des pièces", "Névoa nas salas", "部屋の霧", "房间雾气",
      "Nebbia nelle stanze", "ضباب الغرف" },
    { "A mist drifts low over the floor in the room's own light: barely there indoors, a night ground mist under the open sky. 0%: off",
      "Над полом стелется туман в собственном свете комнаты: в помещениях едва заметный, под открытым небом - ночной приземный туман. 0% - выкл.",
      "Ein Nebel zieht tief über den Boden, im eigenen Licht des Raums: drinnen kaum zu sehen, unter freiem Himmel ein nächtlicher Bodennebel. 0%: aus",
      "Una niebla se desliza a ras del suelo con la luz de la propia sala: apenas visible en interiores, una niebla nocturna a ras de suelo bajo el cielo abierto. 0%: desactivado",
      "Une brume glisse au ras du sol dans la lumière de la pièce : à peine visible à l'intérieur, une brume nocturne rasante sous le ciel ouvert. 0% : désactivé",
      "Uma névoa desliza rente ao chão na luz da própria sala: quase invisível em ambientes fechados, uma névoa noturna rasteira sob o céu aberto. 0%: desligado",
      "部屋自身の光の中、床の上を低く霧が流れます。屋内ではかすかに、空の下では夜の地霧になります。0%:オフ",
      "雾气在房间自身的光线中贴着地面低低飘动：室内几乎看不见，露天下则是夜晚的地面雾。0%：关闭",
      "Una nebbia scorre bassa sul pavimento nella luce propria della stanza: appena visibile al chiuso, una nebbia notturna rasoterra sotto il cielo aperto. 0%: disattivato",
      "ضباب ينساب منخفضاً فوق الأرض في ضوء الغرفة نفسه: بالكاد يُرى في الداخل، وضباب أرضي ليلي تحت السماء المفتوحة. 0%: إيقاف" },
    { "Gun Smoke", "Пороховой дым", "Pulverdampf", "Humo de disparo", "Fumée des armes", "Fumaça dos disparos", "銃の煙", "枪口硝烟",
      "Fumo degli spari", "دخان الطلقات" },
    { "Each shot leaves a puff of smoke at the muzzle, the shotgun a thicker one; a grenade leaves a cloud that settles and melts away. 0%: off",
      "Каждый выстрел оставляет у ствола облачко дыма, дробовик - погуще; граната оставляет облако, которое оседает и тает. 0% - выкл.",
      "Jeder Schuss hinterlässt am Lauf ein Rauchwölkchen, die Schrotflinte ein dichteres; eine Granate hinterlässt eine Wolke, die sich senkt und vergeht. 0%: aus",
      "Cada disparo deja una bocanada de humo en el cañón, la escopeta una más densa; una granada deja una nube que se asienta y se desvanece. 0%: desactivado",
      "Chaque tir laisse une bouffée de fumée au canon, le fusil à pompe une plus épaisse ; une grenade laisse un nuage qui retombe et se dissipe. 0% : désactivé",
      "Cada disparo deixa uma baforada de fumaça no cano, a espingarda uma mais densa; uma granada deixa uma nuvem que assenta e se desfaz. 0%: desligado",
      "撃つたびに銃口に煙が立ち、ショットガンはより濃く残ります。グレネードは沈みながら消えていく煙の雲を残します。0%:オフ",
      "每次射击都会在枪口留下一团烟雾，霰弹枪的更浓；手榴弹会留下一团慢慢沉降、逐渐消散的烟云。0%：关闭",
      "Ogni sparo lascia uno sbuffo di fumo alla bocca dell'arma, il fucile a pompa uno più denso; una granata lascia una nuvola che si posa e svanisce. 0%: disattivato",
      "كل طلقة تترك نفخة دخان عند فوهة السلاح، وبندقية الصيد أكثف؛ والقنبلة تترك سحابة تهبط ثم تذوب. 0%: إيقاف" },
    /* 20.12.2026: the flashlight and its beam */
    { "Flashlight", "Фонарик", "Taschenlampe", "Linterna", "Lampe torche", "Lanterna", "フラッシュライト", "手电筒",
      "Torcia", "المصباح اليدوي" },
    { "Regina carries a flashlight: it lights where the camera looks, and from the gun to the crosshair while she aims. 0%: off",
      "Регина носит фонарик: он светит туда, куда смотрит камера, а в прицеле - от оружия к перекрестию. 0% - выкл.",
      "Regina trägt eine Taschenlampe: Sie leuchtet dorthin, wohin die Kamera blickt, und beim Zielen von der Waffe zum Fadenkreuz. 0%: aus",
      "Regina lleva una linterna: ilumina hacia donde mira la cámara y, al apuntar, desde el arma hasta la mira. 0%: desactivado",
      "Regina porte une lampe torche : elle éclaire là où regarde la caméra et, en visée, de l'arme jusqu'au réticule. 0% : désactivé",
      "Regina carrega uma lanterna: ela ilumina para onde a câmera olha e, ao mirar, da arma até a mira. 0%: desligado",
      "レジーナがフラッシュライトを持ちます。カメラの向く先を照らし、構えている間は銃から照準へ照らします。0%:オフ",
      "雷吉娜随身携带手电筒：照向镜头所看的方向，瞄准时则从枪口照向准星。0%：关闭",
      "Regina porta una torcia: illumina dove guarda la telecamera e, mentre mira, dall'arma al mirino. 0%: disattivato",
      "تحمل ريجينا مصباحاً يدوياً: يضيء حيث تنظر الكاميرا، ومن السلاح إلى علامة التصويب أثناء التصويب. 0%: إيقاف" },
    { "Flashlight Beam", "Луч фонарика", "Lichtkegel der Lampe", "Haz de la linterna", "Faisceau de la lampe", "Feixe da lanterna",
      "ライトの光線", "手电光束", "Fascio della torcia", "شعاع المصباح" },
    { "How much of the flashlight's beam the air shows: the dust in it and the room mist light up. 0%: none",
      "Насколько виден в воздухе луч фонарика: в нём светятся пыль и туман комнаты. 0% - нет.",
      "Wie deutlich der Lichtkegel der Lampe in der Luft zu sehen ist: Staub und Raumnebel leuchten darin auf. 0%: keiner",
      "Cuánto se ve el haz de la linterna en el aire: el polvo y la niebla de la sala se iluminan en él. 0%: ninguno",
      "À quel point le faisceau de la lampe se voit dans l'air : la poussière et la brume de la pièce s'y illuminent. 0% : aucun",
      "Quanto o feixe da lanterna aparece no ar: a poeira e a névoa da sala se iluminam nele. 0%: nenhum",
      "空気中に見えるライトの光線の濃さ。光の中でほこりや部屋の霧が光ります。0%:なし",
      "手电光束在空气中的可见程度：光中的灰尘和房间雾气会被照亮。0%：无",
      "Quanto si vede nell'aria il fascio della torcia: la polvere e la nebbia della stanza vi si illuminano. 0%: nessuno",
      "مدى ظهور شعاع المصباح في الهواء: يتوهج فيه الغبار وضباب الغرفة. 0%: بلا" },
    /* 09.12.2026: GRAPHICS > Experimental > Combat - the ammo counter, the health ring, the critical shot, the blood mist
     * (the header "Combat" is translated above, for the GAME tab) */
    { "Ammo Counter", "Счётчик патронов", "Munitionsanzeige", "Contador de munición", "Compteur de munitions", "Contador de munição",
      "残弾表示", "弹药计数", "Contatore munizioni", "عداد الذخيرة" },
    { "While Regina aims, the rounds in her gun show beside the crosshair, with the shotgun's load; amber when few, red when empty",
      "Пока Регина целится, у прицела видно, сколько патронов в оружии, а у дробовика - и чем он заряжен; мало - янтарный, пусто - красный",
      "Solange Regina zielt, steht neben dem Fadenkreuz, wie viele Patronen in der Waffe sind, bei der Schrotflinte auch die Ladung; wenige: bernsteinfarben, leer: rot",
      "Mientras Regina apunta, junto a la retícula se ven las balas del arma y la carga de la escopeta; ámbar si quedan pocas, rojo si está vacía",
      "Quand Regina vise, les balles de son arme s'affichent près du réticule, avec la charge du fusil à pompe ; ambre s'il en reste peu, rouge si l'arme est vide",
      "Enquanto Regina mira, as balas da arma aparecem junto à retícula, com a carga da espingarda; âmbar quando são poucas, vermelho quando vazia",
      "レジーナが構えている間、照準の横に装填数を表示します(ショットガンは弾の種類も)。残り少ないと琥珀色、空になると赤",
      "蕾吉娜瞄准时，准星旁显示枪内的子弹数，霰弹枪还会显示装填的弹种；子弹不多时为琥珀色，打空时为红色",
      "Mentre Regina mira, accanto al mirino compaiono i colpi nell'arma, con la carica del fucile a pompa; ambra se sono pochi, rosso se è scarica",
      "أثناء تصويب ريجينا يظهر بجانب علامة التصويب عدد الطلقات في سلاحها مع نوع حشوة بندقية الصيد؛ كهرماني عند قلتها وأحمر عند نفادها" },
    { "Health Ring", "Кольцо здоровья", "Lebensring", "Anillo de salud", "Anneau de santé", "Anel de saúde", "体力リング", "生命环",
      "Anello della salute", "حلقة الصحة" },
    { "After a blow or healing, a ring of Regina's health shows for a moment in the bottom right corner",
      "После удара или лечения в правом нижнем углу ненадолго появляется кольцо здоровья Регины",
      "Nach einem Treffer oder einer Heilung erscheint unten rechts kurz ein Ring mit Reginas Gesundheit",
      "Tras un golpe o una curación, un anillo con la salud de Regina aparece un momento en la esquina inferior derecha",
      "Après un coup ou un soin, un anneau de la santé de Regina apparaît un instant en bas à droite",
      "Depois de um golpe ou de uma cura, um anel com a saúde de Regina aparece por um momento no canto inferior direito",
      "攻撃を受けたときや回復したとき、右下にレジーナの体力リングが少しのあいだ表示されます",
      "受到攻击或治疗之后，右下角会短暂显示蕾吉娜的生命环",
      "Dopo un colpo o una cura, un anello con la salute di Regina compare per un momento nell'angolo in basso a destra",
      "بعد ضربة أو علاج تظهر لحظةً في الزاوية السفلية اليمنى حلقة صحة ريجينا" },
    { "Critical Shots", "Критические выстрелы", "Kritische Treffer", "Disparos críticos", "Tirs critiques", "Tiros críticos",
      "クリティカルショット", "暴击射击", "Colpi critici", "طلقات حاسمة" },
    { "Now and then a handgun round strikes three times as hard (in Modern, only with the crosshair settled): a gold flash and a short buzz",
      "Иногда пуля пистолета бьёт втрое сильнее (в современном типе - только при сведённом прицеле): золотая вспышка и короткая вибрация",
      "Ab und zu trifft eine Pistolenkugel dreimal so hart (bei Modern nur mit ruhigem Fadenkreuz): ein goldener Blitz und ein kurzes Vibrieren",
      "De vez en cuando una bala de pistola golpea el triple (en Moderno, solo con la retícula cerrada): un destello dorado y una vibración corta",
      "De temps en temps, une balle de pistolet frappe trois fois plus fort (en Moderne, seulement réticule resserré) : un éclair doré et une brève vibration",
      "De vez em quando uma bala de pistola atinge com o triplo da força (no Moderno, só com a retícula fechada): um brilho dourado e uma vibração curta",
      "ハンドガンの弾がときどき3倍の威力で命中します(モダンでは照準を絞り切ったときのみ)。金色に光り、短く振動します",
      "手枪子弹偶尔会造成三倍伤害(现代模式下仅限准星完全收拢时)：金色闪光并伴有短促振动",
      "Ogni tanto un colpo di pistola colpisce tre volte più forte (in Moderno solo col mirino stretto): un lampo dorato e una breve vibrazione",
      "أحياناً تضرب رصاصة المسدس بثلاثة أضعاف القوة (في النمط الحديث فقط مع علامة تصويب مستقرة): وميض ذهبي واهتزاز قصير" },
    { "Blood Mist", "Кровавая дымка", "Blutnebel", "Niebla de sangre", "Brume de sang", "Névoa de sangue", "血煙", "血雾",
      "Nebbia di sangue", "رذاذ الدم" },
    { "In Modern, where a round goes into a creature a dark red mist bursts out, hangs and settles; thicker from the shotgun and grenades. 0%: off",
      "В современном типе там, где пуля входит в существо, вырывается тёмно-красная дымка, повисает и оседает; от дробовика и гранат - гуще. 0% - выкл.",
      "Bei Modern bricht dort, wo ein Geschoss in eine Kreatur eindringt, ein dunkelroter Nebel hervor, schwebt und sinkt; bei Schrotflinte und Granaten dichter. 0%: aus",
      "En Moderno, donde una bala entra en una criatura brota una niebla rojo oscuro que flota y se asienta; más densa con la escopeta y las granadas. 0%: desactivado",
      "En Moderne, là où une balle entre dans une créature jaillit une brume rouge sombre qui flotte puis retombe ; plus dense au fusil à pompe et à la grenade. 0% : désactivé",
      "No Moderno, onde uma bala entra numa criatura surge uma névoa vermelho-escura que paira e assenta; mais densa com a espingarda e as granadas. 0%: desligado",
      "モダンでは、弾が生き物に当たった場所から暗赤色の血煙が噴き出し、漂って沈みます。ショットガンとグレネードではより濃くなります。0%:オフ",
      "现代模式下，子弹打进生物的位置会喷出暗红色的血雾，悬停后慢慢沉降；霰弹枪和手榴弹的更浓。0%：关闭",
      "In Moderno, dove un proiettile entra in una creatura esplode una nebbia rosso scuro che resta sospesa e si posa; più densa con il fucile a pompa e le granate. 0%: disattivato",
      "في النمط الحديث، حيث تدخل الطلقة في مخلوق ينبثق رذاذ أحمر داكن يعلق في الهواء ثم يهبط؛ أكثف مع بندقية الصيد والقنابل. 0%: إيقاف" },
    /* 11.12.2026: GRAPHICS > Experimental > Combat - the shell casings */
    { "Shell Casings", "Гильзы", "Patronenhülsen", "Casquillos", "Douilles", "Cápsulas", "薬莢", "弹壳", "Bossoli",
      "فوارغ الطلقات" },
    { "Spent cases fly out of the handgun and the shotgun to Regina's right, bounce on the floor and lie there: at 100% till she leaves the room, below that they fade sooner (half a minute at 50%). 0%: off",
      "Стреляные гильзы вылетают из пистолета и дробовика вправо от Регины, отскакивают от пола и лежат на нём: при 100% - пока она не уйдёт из комнаты, меньше - исчезают раньше (полминуты при 50%). 0% - выкл.",
      "Leere Hülsen fliegen aus Pistole und Schrotflinte nach rechts von Regina, springen vom Boden ab und bleiben liegen: bei 100% bis sie den Raum verlässt, darunter verschwinden sie früher (bei 50% eine halbe Minute). 0%: aus",
      "Los casquillos vacíos salen de la pistola y la escopeta hacia la derecha de Regina, rebotan en el suelo y se quedan allí: al 100% hasta que ella sale de la sala; por debajo desaparecen antes (medio minuto al 50%). 0%: desactivado",
      "Les douilles vides jaillissent du pistolet et du fusil à pompe vers la droite de Regina, rebondissent sur le sol et y restent : à 100% jusqu'à ce qu'elle quitte la pièce, en dessous elles disparaissent plus tôt (une demi-minute à 50%). 0% : désactivé",
      "As cápsulas vazias saem da pistola e da espingarda para a direita de Regina, quicam no chão e ficam lá: em 100% até ela sair da sala; abaixo disso somem antes (meio minuto em 50%). 0%: desligado",
      "ハンドガンとショットガンの空薬莢がレジーナの右側へ飛び出し、床で跳ねてそのまま残ります。100%では部屋を出るまで残り、それ未満では早く消えます（50%で30秒）。0%:オフ",
      "手枪和霰弹枪的空弹壳会向蕾吉娜的右侧弹出，在地上弹跳后留在那里：100% 时一直留到她离开房间，低于此值会更早消失（50% 时半分钟）。0%：关闭",
      "I bossoli vuoti escono dalla pistola e dal fucile a pompa alla destra di Regina, rimbalzano sul pavimento e restano lì: al 100% finché lei non lascia la stanza, sotto spariscono prima (mezzo minuto al 50%). 0%: disattivato",
      "تتطاير فوارغ الطلقات من المسدس وبندقية الصيد إلى يمين ريجينا، وترتد عن الأرض ثم تبقى عليها: عند 100% حتى تغادر الغرفة، وأقل من ذلك تختفي أسرع (نصف دقيقة عند 50%). 0%: إيقاف" },
    /* 11.12.2026: GRAPHICS > Experimental > Combat - the live camera, the noise of her shots */
    { "Camera Shake", "Тряска камеры", "Kamerawackeln", "Sacudida de cámara", "Tremblement de caméra", "Tremor da câmera",
      "カメラの揺れ", "镜头震动", "Scossa della telecamera", "اهتزاز الكاميرا" },
    { "In Modern the camera shakes when Regina takes a blow and trembles while the game shakes the pad. 0%: off",
      "В современном типе камера вздрагивает, когда Регина получает удар, и дрожит, пока игра включает вибрацию. 0% - выкл.",
      "Bei Modern wackelt die Kamera, wenn Regina einen Treffer einsteckt, und zittert, während das Spiel den Controller vibrieren lässt. 0%: aus",
      "En Moderno la cámara se sacude cuando Regina recibe un golpe y tiembla mientras el juego hace vibrar el mando. 0%: desactivado",
      "En Moderne, la caméra tremble quand Regina reçoit un coup et frémit pendant que le jeu fait vibrer la manette. 0% : désactivé",
      "No Moderno a câmera treme quando Regina leva um golpe e estremece enquanto o jogo faz o controle vibrar. 0%: desligado",
      "モダンでは、レジーナが攻撃を受けるとカメラが揺れ、ゲームがコントローラーを振動させている間は小さく震えます。0%:オフ",
      "现代模式下，蕾吉娜受到攻击时镜头会晃动，游戏让手柄振动时镜头也会轻轻颤动。0%：关闭",
      "In Moderno la telecamera sobbalza quando Regina subisce un colpo e trema mentre il gioco fa vibrare il controller. 0%: disattivato",
      "في النمط الحديث تهتز الكاميرا عندما تتلقى ريجينا ضربة، وترتجف بينما تجعل اللعبة يد التحكم تهتز. 0%: إيقاف" },
    { "Noise Draws Raptors", "Шум привлекает рапторов", "Lärm lockt Raptoren an", "El ruido atrae raptores",
      "Le bruit attire les raptors", "O barulho atrai raptores", "銃声がラプトルを呼ぶ", "枪声引来迅猛龙", "Il rumore attira i raptor",
      "الضجيج يجذب الرابتورات" },
    { "Raptors hear Regina's shots: the more she fires, the likelier one more comes into a room with raptors. The noise fades in a minute or two",
      "Рапторы слышат выстрелы Регины: чем больше она стреляет, тем вероятнее ещё один раптор в комнате, где они есть. Шум стихает за минуту-две",
      "Raptoren hören Reginas Schüsse: Je mehr sie schießt, desto eher kommt ein weiterer in einen Raum mit Raptoren. Der Lärm verklingt in ein, zwei Minuten",
      "Los raptores oyen los disparos de Regina: cuanto más dispara, más probable es que llegue otro a una sala con raptores. El ruido se apaga en uno o dos minutos",
      "Les raptors entendent les tirs de Regina : plus elle tire, plus il est probable qu'un autre arrive dans une salle à raptors. Le bruit s'éteint en une ou deux minutes",
      "Os raptores ouvem os tiros de Regina: quanto mais ela atira, mais provável que outro apareça numa sala com raptores. O barulho some em um ou dois minutos",
      "ラプトルはレジーナの銃声を聞きつけます。撃つほど、ラプトルのいる部屋にもう1匹現れやすくなります。音は1、2分で静まります",
      "迅猛龙能听到蕾吉娜的枪声：开枪越多，有迅猛龙的房间里越可能再多出一只。声音会在一两分钟内平息",
      "I raptor sentono gli spari di Regina: più spara, più è probabile che un altro arrivi in una stanza con raptor. Il rumore svanisce in un minuto o due",
      "تسمع الرابتورات طلقات ريجينا: كلما أطلقت أكثر زاد احتمال ظهور رابتور آخر في غرفة فيها رابتورات. يخفت الضجيج خلال دقيقة أو اثنتين" },
    /* 04.12.2026: Faster on Steam Deck */
    { "Performance", "Производительность", "Leistung", "Rendimiento", "Performances", "Desempenho", "パフォーマンス", "性能",
      "Prestazioni", "الأداء" },
    { "Faster on Steam Deck", "Быстрее на Steam Deck", "Schneller auf dem Steam Deck", "Más rápido en Steam Deck",
      "Plus rapide sur Steam Deck", "Mais rápido no Steam Deck", "Steam Deckで高速化", "在 Steam Deck 上更快",
      "Più veloce su Steam Deck", "أسرع على Steam Deck" },
    { "For more frames: 720p, FXAA, Low ambient occlusion; Shadows, Lamp Haze, Materials, outlines, relief and detail off",
      "Больше кадров: 720p, FXAA, слабое затенение; выкл. тени, дымка у ламп, материалы, контуры, рельеф и детали",
      "Mehr Bilder: 720p, FXAA, niedrige Umgebungsverdeckung; Schatten, Lampendunst, Materialien, Konturen, Relief, Details aus",
      "Más fotogramas: 720p, FXAA, oclusión ambiental baja; sin sombras, neblina de luces, materiales, contornos, relieve ni detalle",
      "Plus d'images : 720p, FXAA, occlusion ambiante faible ; ombres, brume, matériaux, contours, relief et détail désactivés",
      "Mais quadros: 720p, FXAA, oclusão de ambiente baixa; sem sombras, névoa das luzes, materiais, contornos, relevo e detalhe",
      "フレームレート優先:720p、FXAA、アンビエントオクルージョン弱。影、ランプのもや、マテリアル、輪郭、凹凸、ディテールはオフ",
      "提高帧率：720p、FXAA、环境光遮蔽为弱；关闭阴影、灯光雾气、材质、轮廓、浮雕和细节",
      "Più fotogrammi: 720p, FXAA, occlusione ambientale bassa; ombre, foschia, materiali, contorni, rilievo e dettaglio disattivati",
      "إطارات أكثر: 720p وFXAA وإطباق محيطي منخفض، مع إيقاف الظلال وضباب المصابيح والمواد والحواف والتضاريس والتفاصيل" },
    { "Lighter settings for Steam Deck are on", "Включены облегчённые настройки для Steam Deck",
      "Leichtere Einstellungen für das Steam Deck sind aktiv", "Ajustes más ligeros para Steam Deck activados",
      "Réglages allégés pour Steam Deck activés", "Configurações mais leves para o Steam Deck ativadas",
      "Steam Deck向けの軽い設定にしました", "已启用适合 Steam Deck 的轻量设置", "Impostazioni più leggere per Steam Deck attivate",
      "تم تفعيل إعدادات أخف لجهاز Steam Deck" },
    { "These settings are already light", "Настройки уже облегчены", "Die Einstellungen sind bereits leicht",
      "Los ajustes ya son ligeros", "Les réglages sont déjà allégés", "As configurações já estão leves", "すでに軽い設定です",
      "设置已经是轻量的", "Le impostazioni sono già leggere", "الإعدادات خفيفة بالفعل" },
    /* 03.12.2026: GRAPHICS > Experimental: VHS Chaos and VHS Tape (gpu_vk_raster.cpp vhs_direct) */
    { "VHS Chaos", "Хаос VHS",
      "VHS-Chaos", "Caos VHS",
      "Chaos VHS", "Caos VHS",
      "VHSの乱れ", "VHS 混乱度",
      "Caos VHS", "فوضى VHS" },
    { "How often and how wildly the tape plays up: tracking bands, jumps, rolls, snow, creases, a clogged head. 0%: calm", "Как часто и как сильно шалит плёнка: полосы трекинга, скачки, прокрутка кадра, снег, заломы, грязная головка. 0% - спокойно",
      "Wie oft und wie stark das Band verrücktspielt: Tracking-Streifen, Sprünge, Durchlaufen, Schnee, Knicke, verschmutzter Kopf. 0%: ruhig", "Con qué frecuencia y fuerza falla la cinta: bandas de tracking, saltos, giros de imagen, nieve, pliegues, cabezal sucio. 0%: en calma",
      "À quelle fréquence et avec quelle force la bande se dérègle : bandes de tracking, sauts, défilements, neige, plis, tête encrassée. 0% : calme", "Com que frequência e intensidade a fita falha: faixas de tracking, saltos, rolagens, chuvisco, vincos, cabeçote sujo. 0%: calma",
      "テープが乱れる頻度と激しさ:トラッキングの帯、跳ね、画面の流れ、スノーノイズ、テープの折れ、ヘッドの汚れ。0%:穏やか", "磁带出故障的频率与剧烈程度：跟踪条纹、跳动、画面滚动、雪花、折痕、磁头脏污。0%：平静",
      "Quanto spesso e quanto forte il nastro dà problemi: bande di tracking, salti, scorrimenti, neve, pieghe, testina sporca. 0%: calmo", "مدى تكرار أعطال الشريط وشدتها: أشرطة التتبع، القفزات، تمرير الصورة، التشويش الثلجي، الطيّات، رأس متّسخ. 0%: هادئ" },
    { "VHS Tape", "Кассета VHS",
      "VHS-Kassette", "Cinta VHS",
      "Cassette VHS", "Fita VHS",
      "VHSテープ", "VHS 磁带",
      "Cassetta VHS", "شريط VHS" },
    { "The tape the picture plays from: a fresh one, a rental copy, a worn one, or a copy made from a copy", "С какой кассеты идёт картинка: новая, прокатная, затёртая или копия с копии",
      "Von welcher Kassette das Bild läuft: neu, aus der Videothek, abgenutzt oder eine Kopie einer Kopie", "De qué cinta sale la imagen: nueva, de videoclub, gastada o copia de una copia",
      "La cassette d'où vient l'image : neuve, de vidéoclub, usée ou copie d'une copie", "De que fita vem a imagem: nova, de locadora, gasta ou cópia de uma cópia",
      "映像を再生するテープ:新品、レンタル品、すり減ったテープ、コピーのコピー", "画面来自哪盘磁带：全新、租赁带、磨损带，或翻录的翻录",
      "Da quale cassetta viene l'immagine: nuova, a noleggio, consumata o copia di una copia", "الشريط الذي تُعرض منه الصورة: جديد، أو مستأجر، أو بالٍ، أو نسخة عن نسخة" },
    { "Fresh Tape", "Новая кассета",
      "Neue Kassette", "Cinta nueva",
      "Cassette neuve", "Fita nova",
      "新品テープ", "全新磁带",
      "Cassetta nuova", "شريط جديد" },
    { "Rental Copy", "Прокатная копия",
      "Videotheks-Kopie", "Copia de videoclub",
      "Copie de vidéoclub", "Cópia de locadora",
      "レンタル品", "租赁带",
      "Copia a noleggio", "نسخة مستأجرة" },
    { "Worn Tape", "Затёртая кассета",
      "Abgenutzte Kassette", "Cinta gastada",
      "Cassette usée", "Fita gasta",
      "すり減ったテープ", "磨损磁带",
      "Cassetta consumata", "شريط بالٍ" },
    { "Copy of a Copy", "Копия с копии",
      "Kopie einer Kopie", "Copia de copia",
      "Copie de copie", "Cópia de cópia",
      "コピーのコピー", "翻录的翻录",
      "Copia di copia", "نسخة عن نسخة" },
    /* 05.12.2026: GRAPHICS > Experimental > Low Health (gpu_vk_raster.cpp hurt_direct, dc_hurt.frag) */
    { "Low Health", "Низкое здоровье",
      "Wenig Gesundheit", "Salud baja",
      "Santé faible", "Saúde baixa",
      "体力低下", "低生命值",
      "Salute bassa", "صحة منخفضة" },
    { "Low Health Effect", "Эффект ранения",
      "Effekt bei Verletzung", "Efecto de heridas",
      "Effet de blessure", "Efeito de ferimento",
      "負傷の演出", "受伤效果",
      "Effetto ferite", "تأثير الإصابة" },
    { "As Regina weakens the edges darken and a red mask beats with her heart; a blow flashes red. 0%: off", "Когда Регина слабеет, края темнеют, а красная маска бьётся в такт её сердцу; удар вспыхивает красным. 0% - выкл.",
      "Wird Regina schwächer, dunkeln die Ränder ab und eine rote Maske schlägt mit ihrem Herzen; ein Treffer blitzt rot. 0%: aus", "Cuando Regina se debilita, los bordes se oscurecen y una máscara roja late con su corazón; un golpe destella en rojo. 0%: desactivado",
      "Quand Regina faiblit, les bords s'assombrissent et un masque rouge bat avec son cœur ; un coup jette un éclair rouge. 0% : désactivé", "Quando Regina enfraquece, as bordas escurecem e uma máscara vermelha pulsa com o coração dela; um golpe pisca em vermelho. 0%: desligado",
      "レジーナが弱るほど画面の端が暗くなり、赤いマスクが鼓動に合わせて脈打ちます。攻撃を受けると赤く光ります。0%:オフ", "蕾吉娜越虚弱，画面边缘越暗，红色遮罩随她的心跳搏动；受到攻击时边缘闪红。0%：关闭",
      "Quando Regina si indebolisce, i bordi si scuriscono e una maschera rossa pulsa col suo cuore; un colpo lampeggia di rosso. 0%: disattivato", "كلما ضعفت ريجينا أظلمت الحواف ونبض قناع أحمر مع قلبها؛ والضربة تومض بالأحمر. 0%: إيقاف" },
    { "Low Health Style", "Стиль ранения",
      "Verletzungsstil", "Estilo de heridas",
      "Style de blessure", "Estilo de ferimento",
      "負傷の演出スタイル", "受伤效果风格",
      "Stile ferite", "نمط الإصابة" },
    { "Classic: darker edges and a red pulse. Remake: also veins, colour draining away and the edges smearing on each beat", "Классика: тёмные края и красный пульс. Ремейк: ещё прожилки, блёкнущий цвет и края, смазанные на каждом ударе сердца",
      "Klassisch: dunkle Ränder und ein roter Puls. Remake: dazu Adern, verblassende Farben und Ränder, die bei jedem Schlag verwischen", "Clásico: bordes oscuros y un pulso rojo. Remake: además venas, color que se apaga y bordes que se emborronan con cada latido",
      "Classique : bords sombres et pouls rouge. Remake : en plus des veines, des couleurs qui pâlissent et des bords flous à chaque battement", "Clássico: bordas escuras e um pulso vermelho. Remake: também veias, cores desbotando e bordas que borram a cada batida",
      "クラシック:暗い縁と赤い脈動。リメイク:さらに血管、色あせ、鼓動ごとににじむ縁", "经典：边缘变暗并有红色脉动。重制版：另有血管纹路、褪色，以及每次心跳时变模糊的边缘",
      "Classico: bordi scuri e un battito rosso. Remake: anche vene, colori che sbiadiscono e bordi che sfocano a ogni battito", "كلاسيكي: حواف داكنة ونبض أحمر. ريميك: وأيضاً عروق وألوان تبهت وحواف تتشوش مع كل نبضة" },
    { "Classic", "Классика",
      "Klassisch", "Clásico",
      "Classique", "Clássico",
      "クラシック", "经典",
      "Classico", "كلاسيكي" },
    { "Remake", "Ремейк",
      "Remake", "Remake",
      "Remake", "Remake",
      "リメイク", "重制版",
      "Remake", "ريميك" },
    { "Heartbeat Vibration", "Вибрация сердцебиения",
      "Herzschlag-Vibration", "Vibración del latido",
      "Vibration du cœur", "Vibração dos batimentos",
      "鼓動の振動", "心跳振动",
      "Vibrazione del battito", "اهتزاز نبض القلب" },
    { "In danger the pad beats with Regina's heart, as strongly as its vibration is set", "В опасности геймпад бьётся в такт сердцу Регины - с той силой, что задана для вибрации",
      "In Gefahr schlägt das Gamepad mit Reginas Herz, so stark wie seine Vibration eingestellt ist", "En peligro el mando late con el corazón de Regina, con la fuerza de vibración ajustada",
      "En danger, la manette bat avec le cœur de Regina, aussi fort que sa vibration est réglée", "Em perigo o controle pulsa com o coração de Regina, com a força de vibração definida",
      "危険な状態では、コントローラーがレジーナの鼓動に合わせて振動します(強さは振動の設定どおり)", "危险状态下，手柄会随蕾吉娜的心跳振动，强度取决于振动设置",
      "In pericolo il controller pulsa col cuore di Regina, con la forza di vibrazione impostata", "في الخطر تنبض يد التحكم مع قلب ريجينا بقوة الاهتزاز المضبوطة" },
    /* 09.12.2026: GRAPHICS > Experimental > Upscaling (gpu_vk_raster.cpp fsr_*, main.cpp dc_raster_copy) */
    { "Upscaling", "Масштабирование",
      "Hochskalierung", "Escalado",
      "Mise à l'échelle", "Ampliação",
      "アップスケーリング", "画面放大",
      "Ridimensionamento", "تكبير الصورة" },
    /* 22.12.2026: GRAPHICS > Dynamic Resolution (gpu_vk_raster.cpp dcvk_dyn_frame) */
    { "Dynamic Resolution", "Динамическое разрешение",
      "Dynamische Auflösung", "Resolución dinámica",
      "Résolution dynamique", "Resolução dinâmica",
      "動的解像度", "动态分辨率",
      "Risoluzione dinamica", "دقة ديناميكية" },
    { "Draws the 3D picture with fewer lines while the video card cannot keep up with the Frame Rate, and at full Render Resolution when it can",
      "Рисует 3D-картинку меньшим числом строк, пока видеокарта не успевает за частотой кадров, и снова в полном разрешении рендера, когда успевает",
      "Zeichnet das 3D-Bild mit weniger Zeilen, solange die Grafikkarte die Bildrate nicht schafft, und wieder in voller Renderauflösung, sobald sie es schafft",
      "Dibuja la imagen 3D con menos líneas mientras la tarjeta gráfica no alcanza la velocidad de fotogramas, y de nuevo a la resolución de renderizado completa cuando puede",
      "Dessine l'image 3D avec moins de lignes tant que la carte graphique ne suit pas la fréquence d'images, puis de nouveau en pleine résolution de rendu",
      "Desenha a imagem 3D com menos linhas enquanto a placa de vídeo não acompanha a taxa de quadros, e de novo na resolução de renderização completa quando consegue",
      "ビデオカードがフレームレートに追いつかない間は3D映像の行数を減らして描画し、余裕が戻ると元のレンダリング解像度に戻します",
      "显卡跟不上帧率时以更少的行数绘制 3D 画面，有余力时恢复完整的渲染分辨率",
      "Disegna l'immagine 3D con meno righe finché la scheda video non regge la frequenza dei fotogrammi, e di nuovo alla risoluzione di rendering piena quando ce la fa",
      "يرسم الصورة ثلاثية الأبعاد بعدد أسطر أقل ما دامت بطاقة الرسومات لا تلحق بمعدل الإطارات، ثم يعود إلى دقة التصيير الكاملة عندما تستطيع" },
    { "Upscaling Filter", "Фильтр масштабирования",
      "Skalierungsfilter", "Filtro de escalado",
      "Filtre de mise à l'échelle", "Filtro de ampliação",
      "アップスケーリング方式", "放大方式",
      "Filtro di ridimensionamento", "مرشح التكبير" },
    { "How the picture is enlarged to the screen: a smooth stretch, or AMD FSR 1.0 - crisp edges and fine detail. Only when the screen is bigger than the picture",
      "Как картинка увеличивается до экрана: плавное растяжение или AMD FSR 1.0 - чёткие края и мелкие детали. Только когда экран больше картинки",
      "Wie das Bild auf den Bildschirm vergrößert wird: weiches Strecken oder AMD FSR 1.0 - scharfe Kanten und feine Details. Nur wenn der Bildschirm größer als das Bild ist",
      "Cómo se amplía la imagen a la pantalla: un estirado suave o AMD FSR 1.0, con bordes nítidos y detalles finos. Solo cuando la pantalla es mayor que la imagen",
      "Comment l'image est agrandie à l'écran : un étirement doux, ou AMD FSR 1.0 - des bords nets et des détails fins. Seulement si l'écran est plus grand que l'image",
      "Como a imagem é ampliada para a tela: um esticamento suave ou AMD FSR 1.0 - bordas nítidas e detalhes finos. Só quando a tela é maior que a imagem",
      "映像を画面まで拡大する方法:なめらかな引き伸ばし、またはAMD FSR 1.0(くっきりした輪郭と細部)。画面が映像より大きいときのみ",
      "画面放大到屏幕的方式：平滑拉伸，或 AMD FSR 1.0——边缘清晰、细节丰富。仅在屏幕大于画面时生效",
      "Come l'immagine viene ingrandita sullo schermo: uno stiramento morbido o AMD FSR 1.0, con bordi nitidi e dettagli fini. Solo se lo schermo è più grande dell'immagine",
      "طريقة تكبير الصورة إلى الشاشة: تمديد ناعم، أو AMD FSR 1.0 بحواف حادة وتفاصيل دقيقة. فقط عندما تكون الشاشة أكبر من الصورة" },
    { "Bilinear", "Билинейный",
      "Bilinear", "Bilineal",
      "Bilinéaire", "Bilinear",
      "バイリニア", "双线性",
      "Bilineare", "ثنائي الخطية" },
    { "FSR Sharpness", "Резкость FSR",
      "FSR-Schärfe", "Nitidez de FSR",
      "Netteté FSR", "Nitidez do FSR",
      "FSRのシャープネス", "FSR 锐化",
      "Nitidezza FSR", "حدة FSR" },
    { "How sharp FSR makes the enlarged picture; with FSR it takes the place of Sharpening. 0%: none",
      "Насколько резкой FSR делает увеличенную картинку; с FSR она заменяет «Резкость». 0% - без неё",
      "Wie scharf FSR das vergrößerte Bild macht; mit FSR ersetzt sie das Nachschärfen. 0%: keine",
      "Qué tan nítida deja FSR la imagen ampliada; con FSR sustituye al Enfoque. 0%: ninguna",
      "La netteté que FSR donne à l'image agrandie ; avec FSR, elle remplace l'Accentuation. 0% : aucune",
      "Quão nítida o FSR deixa a imagem ampliada; com FSR substitui a Nitidez. 0%: nenhuma",
      "FSRで拡大した映像のシャープさ。FSR使用時は「シャープネス」の代わりになります。0%:なし",
      "FSR 放大后画面的锐利程度；启用 FSR 时取代“锐化”。0%：无",
      "Quanto FSR rende nitida l'immagine ingrandita; con FSR sostituisce la Nitidezza. 0%: nessuna",
      "مدى حدة الصورة المكبرة بواسطة FSR؛ ومع FSR تحل محل زيادة الحدة. 0%: بلا حدة" },
    /* 09.12.2026: the words of the new-game screen in the letters of the title strips (gpu.c ng_build) - capitals, as
     * the strips have them; their language is that of the game's strips (dc_tr_lang), not of the menu. Spanish without
     * the accent, as its FACIL has none */
    { "HARD", "СЛОЖНО", "SCHWER", "DIFICIL", "DIFFICILE", "DIFÍCIL", "ハード", "困难", "DIFFICILE", "صعب" },
    { "RANDOMIZER", "РАНДОМАЙЗЕР", "RANDOMIZER", "ALEATORIO", "ALÉATOIRE", "ALEATÓRIO", "ランダマイザー", "随机化",
      "CASUALE", "عشوائي" },
    { "ON", "ВКЛ", "AN", "SÍ", "OUI", "SIM", "オン", "开", "SÌ", "تشغيل" },
    { "OFF", "ВЫКЛ", "AUS", "NO", "NON", "NÃO", "オフ", "关", "NO", "إيقاف" },
    /* 01.11.2026: вкладка CHEATS (main.cpp, DC_PAGE_CHEATS) - подписи, группы, значения, пояснения */
    { "CHEATS", "ЧИТЫ", "CHEATS", "TRUCOS", "TRICHES", "TRAPAÇAS", "チート", "作弊", "TRUCCHI", "الغش" },
    { "Cheats On",
      "Читы включены",
      "Cheats an",
      "Trucos activados",
      "Triches activées",
      "Trapaças ativadas",
      "チート有効",
      "启用作弊",
      "Trucchi attivi",
      "تفعيل الغش" },
    { "Health", "Здоровье", "Gesundheit", "Salud", "Santé", "Saúde", "体力", "生命值", "Salute", "الصحة" },
    { "Damage Taken",
      "Получаемый урон",
      "Erlittener Schaden",
      "Daño recibido",
      "Dégâts subis",
      "Dano recebido",
      "被ダメージ",
      "受到的伤害",
      "Danni subiti",
      "الضرر المتلقى" },
    { "Regeneration",
      "Восстановление",
      "Regeneration",
      "Regeneración",
      "Régénération",
      "Regeneração",
      "自動回復",
      "自动恢复",
      "Rigenerazione",
      "التجدد" },
    { "No Bleeding",
      "Без кровотечения",
      "Keine Blutung",
      "Sin sangrado",
      "Pas de saignement",
      "Sem sangramento",
      "出血なし",
      "无出血",
      "Nessuna emorragia",
      "بلا نزيف" },
    { "Health Bar",
      "Шкала здоровья",
      "Gesundheitsleiste",
      "Barra de salud",
      "Barre de santé",
      "Barra de saúde",
      "体力ゲージ",
      "生命条",
      "Barra della salute",
      "شريط الصحة" },
    { "Move Speed",
      "Скорость ходьбы",
      "Laufgeschwindigkeit",
      "Velocidad de movimiento",
      "Vitesse de déplacement",
      "Velocidade de movimento",
      "移動速度",
      "移动速度",
      "Velocità di movimento",
      "سرعة الحركة" },
    { "Costume", "Костюм", "Kostüm", "Traje", "Costume", "Traje", "コスチューム", "服装", "Costume", "الزي" },
    { "Play As",
      "Играть за",
      "Spielen als",
      "Jugar como",
      "Jouer en tant que",
      "Jogar como",
      "プレイキャラクター",
      "扮演角色",
      "Gioca come",
      "اللعب بشخصية" },
    { "Unseen",
      "Незаметность",
      "Unbemerkt",
      "Inadvertida",
      "Inaperçue",
      "Despercebida",
      "気づかれない",
      "隐匿",
      "Inosservata",
      "غير مرئية" },
    { "Infinite Ammo",
      "Бесконечные патроны",
      "Unendlich Munition",
      "Munición infinita",
      "Munitions infinies",
      "Munição infinita",
      "弾薬無限",
      "无限弹药",
      "Munizioni infinite",
      "ذخيرة لا نهائية" },
    { "No Reload",
      "Без перезарядки",
      "Kein Nachladen",
      "Sin recarga",
      "Sans rechargement",
      "Sem recarregar",
      "リロード不要",
      "无需装填",
      "Senza ricarica",
      "بلا إعادة تلقيم" },
    { "Damage Dealt",
      "Наносимый урон",
      "Verursachter Schaden",
      "Daño causado",
      "Dégâts infligés",
      "Dano causado",
      "与ダメージ",
      "造成的伤害",
      "Danni inflitti",
      "الضرر المسبب" },
    { "One-Hit Kills",
      "С одного попадания",
      "Ein Treffer genügt",
      "Muerte de un golpe",
      "Mort en un coup",
      "Morte com um tiro",
      "一撃必殺",
      "一击必杀",
      "Uccisioni con un colpo",
      "قتل بضربة واحدة" },
    { "Rapid Fire",
      "Быстрая стрельба",
      "Schnellfeuer",
      "Disparo rápido",
      "Tir rapide",
      "Tiro rápido",
      "連射",
      "速射",
      "Fuoco rapido",
      "إطلاق سريع" },
    { "Fire Speed",
      "Скорость стрельбы",
      "Feuerrate",
      "Velocidad de disparo",
      "Cadence de tir",
      "Velocidade de disparo",
      "射撃速度",
      "射击速度",
      "Velocità di fuoco",
      "سرعة إطلاق النار" },
    { "All Weapons",
      "Всё оружие",
      "Alle Waffen",
      "Todas las armas",
      "Toutes les armes",
      "Todas as armas",
      "全武器",
      "全部武器",
      "Tutte le armi",
      "كل الأسلحة" },
    { "Endless Grenade Gun",
      "Бесконечный гранатомёт",
      "Endloser Granatwerfer",
      "Lanzagranadas infinito",
      "Lance-grenades infini",
      "Lança-granadas infinito",
      "無限グレネードガン",
      "无限榴弹枪",
      "Lanciagranate infinito",
      "قاذف قنابل لا نهائي" },
    { "Ammo per Pickup",
      "Патронов с находки",
      "Munition pro Fund",
      "Munición por hallazgo",
      "Munitions par ramassage",
      "Munição por coleta",
      "拾得時の弾数",
      "每次拾取弹药",
      "Munizioni per raccolta",
      "الذخيرة لكل التقاط" },
    { "Healing Power",
      "Сила лечения",
      "Heilkraft",
      "Poder de curación",
      "Puissance des soins",
      "Poder de cura",
      "回復量",
      "治疗效果",
      "Potere curativo",
      "قوة العلاج" },
    { "Items Not Used Up",
      "Предметы не тратятся",
      "Gegenstände bleiben",
      "Objetos sin gastar",
      "Objets non consommés",
      "Itens não se gastam",
      "アイテム無消費",
      "物品不消耗",
      "Oggetti non consumati",
      "العناصر لا تستهلك" },
    { "Boxes Without Plugs",
      "Ящики без штекеров",
      "Kisten ohne Stecker",
      "Cajas sin enchufes",
      "Boîtes sans prises",
      "Caixas sem plugues",
      "プラグ不要の箱",
      "无需插头的箱子",
      "Casse senza spine",
      "صناديق بلا قوابس" },
    { "All Maps",
      "Все карты",
      "Alle Karten",
      "Todos los mapas",
      "Toutes les cartes",
      "Todos os mapas",
      "全マップ",
      "全部地图",
      "Tutte le mappe",
      "كل الخرائط" },
    { "Handgun Bullets",
      "Патроны пистолета",
      "Pistolenmunition",
      "Balas de pistola",
      "Balles de pistolet",
      "Balas de pistola",
      "ハンドガンの弾",
      "手枪子弹",
      "Proiettili per pistola",
      "رصاص المسدس" },
    { "Shotgun Shells",
      "Патроны дробовика",
      "Schrotpatronen",
      "Cartuchos de escopeta",
      "Cartouches de fusil à pompe",
      "Cartuchos de espingarda",
      "ショットガンの弾",
      "霰弹枪子弹",
      "Cartucce per fucile",
      "خراطيش البندقية" },
    { "Grenades", "Гранаты", "Granaten", "Granadas", "Grenades", "Granadas", "グレネード弾", "榴弹", "Granate", "القنابل" },
    { "Darts", "Дротики", "Pfeile", "Dardos", "Fléchettes", "Dardos", "ダート", "飞镖", "Dardi", "السهام" },
    { "Appearance Chance",
      "Шанс появления",
      "Erscheinungschance",
      "Probabilidad de aparición",
      "Chance d'apparition",
      "Chance de aparição",
      "出現率",
      "出现几率",
      "Probabilità di comparsa",
      "فرصة الظهور" },
    { "Dinosaur Speed",
      "Скорость динозавров",
      "Dinosaurier-Tempo",
      "Velocidad de los dinosaurios",
      "Vitesse des dinosaures",
      "Velocidade dos dinossauros",
      "恐竜の速度",
      "恐龙速度",
      "Velocità dei dinosauri",
      "سرعة الديناصورات" },
    { "Follow Through Doors",
      "Идут за дверь",
      "Folgen durch Türen",
      "Siguen por las puertas",
      "Suivent par les portes",
      "Seguem pelas portas",
      "ドアを越えて追跡",
      "穿门追击",
      "Seguono oltre le porte",
      "اللحاق عبر الأبواب" },
    { "Frozen Dinosaurs",
      "Динозавры стоят",
      "Erstarrte Dinosaurier",
      "Dinosaurios congelados",
      "Dinosaures figés",
      "Dinossauros congelados",
      "恐竜停止",
      "恐龙静止",
      "Dinosauri immobili",
      "ديناصورات متجمدة" },
    { "Dinosaur Kind",
      "Вид динозавров",
      "Dinosaurierart",
      "Tipo de dinosaurio",
      "Type de dinosaure",
      "Tipo de dinossauro",
      "恐竜の種類",
      "恐龙种类",
      "Tipo di dinosauro",
      "نوع الديناصورات" },
    { "Freeze Timers",
      "Таймеры стоят",
      "Timer anhalten",
      "Congelar temporizadores",
      "Figer les minuteurs",
      "Congelar cronômetros",
      "タイマー停止",
      "冻结计时器",
      "Blocca i timer",
      "إيقاف المؤقتات" },
    { "Stop Play Time",
      "Время игры стоит",
      "Spielzeit anhalten",
      "Detener tiempo de juego",
      "Arrêter le temps de jeu",
      "Parar tempo de jogo",
      "プレイ時間停止",
      "停止游戏时间",
      "Ferma il tempo di gioco",
      "إيقاف وقت اللعب" },
    { "Save at Any Door",
      "Сохранение у любой двери",
      "Speichern an jeder Tür",
      "Guardar en cualquier puerta",
      "Sauvegarde à chaque porte",
      "Salvar em qualquer porta",
      "どのドアでもセーブ",
      "任意门前存档",
      "Salva a ogni porta",
      "الحفظ عند أي باب" },
    { "Unlock Extras",
      "Открыть бонусы",
      "Extras freischalten",
      "Desbloquear extras",
      "Débloquer les bonus",
      "Desbloquear extras",
      "特典を解放",
      "解锁额外内容",
      "Sblocca extra",
      "فتح الإضافات" },
    { "Game Speed",
      "Скорость игры",
      "Spielgeschwindigkeit",
      "Velocidad del juego",
      "Vitesse du jeu",
      "Velocidade do jogo",
      "ゲーム速度",
      "游戏速度",
      "Velocità di gioco",
      "سرعة اللعبة" },
    { "The whole game runs faster or slower: Regina, dinosaurs, timers and scenes. The sound goes higher or lower with it",
      "Вся игра идёт быстрее или медленнее: Регина, динозавры, таймеры и сцены. Звук вместе с ней звучит выше или ниже",
      "Das ganze Spiel läuft schneller oder langsamer: Regina, Dinosaurier, Timer und Szenen. Der Ton wird dabei höher oder tiefer",
      "Todo el juego va más rápido o más despacio: Regina, dinosaurios, temporizadores y escenas. El sonido se vuelve más agudo o más grave",
      "Tout le jeu va plus vite ou plus lentement : Regina, dinosaures, minuteurs et scènes. Le son devient plus aigu ou plus grave",
      "O jogo inteiro fica mais rápido ou mais lento: Regina, dinossauros, cronômetros e cenas. O som fica mais agudo ou mais grave",
      "ゲーム全体が速く、または遅くなります:レジーナ、恐竜、タイマー、イベントシーン。音もそれに合わせて高く、または低くなります",
      "整个游戏变快或变慢：瑞吉娜、恐龙、计时器和过场。声音也随之变高或变低",
      "Tutto il gioco va più veloce o più lento: Regina, dinosauri, timer e scene. Il suono diventa più acuto o più grave",
      "تعمل اللعبة كلها أسرع أو أبطأ: ريجينا والديناصورات والمؤقتات والمشاهد. ويصبح الصوت معها أعلى أو أخفض" },
    { "Regina", "Регина", "Regina", "Regina", "Regina", "Regina", "レジーナ", "瑞吉娜", "Regina", "ريجينا" },
    { "Weapons", "Оружие", "Waffen", "Armas", "Armes", "Armas", "武器", "武器", "Armi", "الأسلحة" },
    { "Items", "Предметы", "Gegenstände", "Objetos", "Objets", "Itens", "アイテム", "物品", "Oggetti", "العناصر" },
    { "Dinosaurs",
      "Динозавры",
      "Dinosaurier",
      "Dinosaurios",
      "Dinosaures",
      "Dinossauros",
      "恐竜",
      "恐龙",
      "Dinosauri",
      "الديناصورات" },
    { "Game", "Игра", "Spiel", "Juego", "Jeu", "Jogo", "ゲーム", "游戏", "Gioco", "اللعبة" },
    { "As in Game",
      "Как в игре",
      "Wie im Spiel",
      "Como en el juego",
      "Comme dans le jeu",
      "Como no jogo",
      "ゲームどおり",
      "与游戏相同",
      "Come nel gioco",
      "كما في اللعبة" },
    { "Always Full",
      "Всегда полное",
      "Immer voll",
      "Siempre llena",
      "Toujours pleine",
      "Sempre cheia",
      "常に満タン",
      "始终满值",
      "Sempre piena",
      "ممتلئة دائما" },
    { "No Damage",
      "Без урона",
      "Kein Schaden",
      "Sin daño",
      "Aucun dégât",
      "Sem dano",
      "ダメージなし",
      "无伤害",
      "Nessun danno",
      "بلا ضرر" },
    { "As Chosen",
      "Как выбрано",
      "Wie gewählt",
      "Según lo elegido",
      "Comme choisi",
      "Como escolhido",
      "選択どおり",
      "按所选",
      "Come scelto",
      "كما تم اختياره" },
    { "Normal", "Обычный", "Normal", "Normal", "Normal", "Normal", "ノーマル", "普通", "Normale", "عادي" },
    { "Army", "Армейский", "Armee", "Militar", "Armée", "Militar", "アーミー", "军装", "Militare", "عسكري" },
    { "Battle", "Боевой", "Kampf", "Combate", "Combat", "Combate", "バトル", "战斗", "Battaglia", "قتالي" },
    { "Ancient", "Древний", "Antik", "Antiguo", "Antique", "Antigo", "古代", "古代", "Antico", "قديم" },
    { "Gail", "Гейл", "Gail", "Gail", "Gail", "Gail", "ゲイル", "盖尔", "Gail", "غيل" },
    { "Rick", "Рик", "Rick", "Rick", "Rick", "Rick", "リック", "里克", "Rick", "ريك" },
    { "Kirk", "Кирк", "Kirk", "Kirk", "Kirk", "Kirk", "カーク", "柯克", "Kirk", "كيرك" },
    { "Tom", "Том", "Tom", "Tom", "Tom", "Tom", "トム", "汤姆", "Tom", "توم" },
    { "Never", "Никогда", "Nie", "Nunca", "Jamais", "Nunca", "しない", "从不", "Mai", "أبدا" },
    { "Always", "Всегда", "Immer", "Siempre", "Toujours", "Sempre", "常に", "总是", "Sempre", "دائما" },
    /* 06.12.2026 вечер: шкалы здоровья - значение After Damage */
    { "After Damage", "После урона", "Nach Schaden", "Tras el daño", "Après dégâts", "Após dano", "ダメージ後", "受伤后", "Dopo il danno",
      "بعد الضرر" },
    { "Raptors", "Рапторы", "Raptoren", "Raptores", "Raptors", "Raptores", "ラプトル", "迅猛龙", "Raptor", "الرابتورات" },
    { "Pteranodons",
      "Птеранодоны",
      "Pteranodons",
      "Pteranodontes",
      "Ptéranodons",
      "Pteranodontes",
      "プテラノドン",
      "无齿翼龙",
      "Pteranodonti",
      "البتيرانودونات" },
    { "Random", "Случайно", "Zufällig", "Aleatorio", "Aléatoire", "Aleatório", "ランダム", "随机", "Casuale", "عشوائي" },
    { "Off: every cheat below is off and keeps its value",
      "Выкл - все читы ниже выключены, их значения остаются",
      "Aus: Alle Cheats unten sind aus und behalten ihren Wert",
      "No: todos los trucos de abajo se desactivan y conservan su valor",
      "Non : toutes les triches ci-dessous sont désactivées et gardent leur valeur",
      "Não: todas as trapaças abaixo ficam desativadas e mantêm seu valor",
      "オフ:下のチートをすべて無効にします。値はそのまま残ります",
      "关：下方所有作弊均关闭，数值保留",
      "No: tutti i trucchi qui sotto sono disattivati e mantengono il loro valore",
      "إيقاف: تتوقف كل خيارات الغش أدناه وتبقى قيمها" },
    { "Always Full: health is full again after every hit. No Damage: hits take no health",
      "Всегда полное - после каждого удара здоровье снова полное. Без урона - удары не отнимают здоровье",
      "Immer voll: Nach jedem Treffer ist die Gesundheit wieder voll. Kein Schaden: Treffer kosten keine Gesundheit",
      "Siempre llena: la salud vuelve a estar llena tras cada golpe. Sin daño: los golpes no quitan salud",
      "Toujours pleine : la santé redevient pleine après chaque coup. Aucun dégât : les coups n'enlèvent pas de santé",
      "Sempre cheia: a saúde volta a ficar cheia após cada golpe. Sem dano: os golpes não tiram saúde",
      "常に満タン:攻撃を受けるたびに体力が満タンに戻ります。ダメージなし:攻撃で体力が減りません",
      "始终满值：每次受击后生命值恢复满值。无伤害：受击不扣生命值",
      "Sempre piena: la salute torna piena dopo ogni colpo. Nessun danno: i colpi non tolgono salute",
      "ممتلئة دائما: تمتلئ الصحة من جديد بعد كل ضربة. بلا ضرر: لا تنقص الضربات الصحة" },
    { "Infinite",
      "Бесконечно",
      "Unendlich",
      "Infinito",
      "Infini",
      "Infinito",
      "無限",
      "无限",
      "Infinito",
      "لا نهائي" },
    { "One Hit",
      "С одного попадания",
      "Ein Treffer",
      "Un golpe",
      "Un coup",
      "Um acerto",
      "一撃",
      "一击",
      "Un colpo",
      "ضربة واحدة" },
    { "Frozen",
      "Неподвижны",
      "Erstarrt",
      "Congelados",
      "Figés",
      "Congelados",
      "停止",
      "静止",
      "Immobili",
      "متجمدة" },
    { "How hard the dinosaurs hit Regina. No Damage: hits take no health",
      "Сила ударов динозавров по Регине. Без урона - удары не отнимают здоровье",
      "Wie stark die Dinosaurier Regina treffen. Kein Schaden: Treffer kosten keine Gesundheit",
      "La fuerza con que los dinosaurios golpean a Regina. Sin daño: los golpes no quitan salud",
      "La force des coups des dinosaures sur Regina. Aucun dégât : les coups n'enlèvent pas de santé",
      "A força com que os dinossauros atingem Regina. Sem dano: os golpes não tiram saúde",
      "恐竜の攻撃がレジーナに与える強さ。ダメージなし:攻撃で体力が減りません",
      "恐龙对瑞吉娜的攻击强度。无伤害：受击不扣生命值",
      "Quanto forte i dinosauri colpiscono Regina. Nessun danno: i colpi non tolgono salute",
      "قوة ضربات الديناصورات على ريجينا. بلا ضرر: لا تنقص الضربات الصحة" },
    { "A share of full health that comes back by itself every second. Always Full: health is full again after every hit",
      "Доля полного здоровья, которая прибывает сама каждую секунду. Всегда полное - после каждого удара здоровье снова полное",
      "Ein Anteil der vollen Gesundheit, der jede Sekunde von selbst zurückkommt. Immer voll: Nach jedem Treffer ist die Gesundheit wieder voll",
      "Una parte de la salud total que se recupera sola cada segundo. Siempre llena: la salud vuelve a estar llena tras cada golpe",
      "Une part de la santé maximale qui revient d'elle-même chaque seconde. Toujours pleine : la santé redevient pleine après chaque coup",
      "Uma parte da saúde total que volta sozinha a cada segundo. Sempre cheia: a saúde volta a ficar cheia após cada golpe",
      "最大体力のうち毎秒自動で回復する割合。常に満タン:攻撃を受けるたびに体力が満タンに戻ります",
      "每秒自动恢复的满生命值比例。始终满值：每次受击后生命值恢复满值",
      "Una parte della salute piena che torna da sola ogni secondo. Sempre piena: la salute torna piena dopo ogni colpo",
      "نسبة من الصحة الكاملة تعود تلقائيا كل ثانية. ممتلئة دائما: تمتلئ الصحة من جديد بعد كل ضربة" },
    { "How much ammo a pickup gives, and the first contents of emergency boxes. Infinite: shots do not use up ammo",
      "Сколько патронов даёт находка, и первое содержимое аварийных ящиков. Бесконечно - выстрелы не тратят патроны",
      "Wie viel Munition ein Fund bringt, und der erste Inhalt der Notfallkisten. Unendlich: Schüsse verbrauchen keine Munition",
      "Cuánta munición da cada hallazgo y el contenido inicial de las cajas de emergencia. Infinito: los disparos no gastan munición",
      "Combien de munitions donne un ramassage, et le contenu initial des boîtes d'urgence. Infini : les tirs ne consomment pas de munitions",
      "Quanta munição cada coleta dá, e o conteúdo inicial das caixas de emergência. Infinito: os tiros não gastam munição",
      "拾うたびに得られる弾数と、非常用ボックスの最初の中身。無限:撃っても弾薬が減りません",
      "每次拾取获得的弹药量，以及应急箱的初始内容。无限：射击不消耗弹药",
      "Quante munizioni dà ogni raccolta e il contenuto iniziale delle casse di emergenza. Infinito: i colpi non consumano munizioni",
      "كمية الذخيرة من كل التقاط والمحتوى الأول لصناديق الطوارئ. لا نهائي: لا يستهلك إطلاق النار الذخيرة" },
    { "How much health every dinosaur has: how many hits it takes to fall. One Hit: it falls from the first hit, except the Tyrannosaurus",
      "Сколько здоровья у каждого динозавра: сколько попаданий нужно, чтобы он упал. С одного попадания - падает с первого, кроме тиранозавра",
      "Wie viel Gesundheit jeder Dinosaurier hat: wie viele Treffer er braucht, bis er fällt. Ein Treffer: Er fällt beim ersten, außer dem Tyrannosaurus",
      "Cuánta salud tiene cada dinosaurio: cuántos impactos hacen falta para que caiga. Un golpe: cae al primero, salvo el tiranosaurio",
      "La santé de chaque dinosaure : combien de coups il faut pour qu'il tombe. Un coup : il tombe au premier, sauf le tyrannosaure",
      "Quanta saúde cada dinossauro tem: quantos acertos são precisos para ele cair. Um acerto: cai no primeiro, exceto o tiranossauro",
      "恐竜それぞれの体力。倒すのに必要な命中数が変わります。一撃:ティラノサウルス以外は最初の一撃で倒れます",
      "每只恐龙的生命值：需要命中多少次才会倒下。一击：第一次命中即倒下，霸王龙除外",
      "Quanta salute ha ogni dinosauro: quanti colpi servono per abbatterlo. Un colpo: cade al primo, tranne il tirannosauro",
      "مقدار صحة كل ديناصور: كم إصابة يحتاج حتى يسقط. ضربة واحدة: يسقط من أول إصابة، ما عدا التيرانوصور" },
    { "Dinosaurs move faster or slower. Frozen: they stand still, shots still hurt them",
      "Динозавры двигаются быстрее или медленнее. Неподвижны - стоят на месте, выстрелы их по-прежнему ранят",
      "Dinosaurier bewegen sich schneller oder langsamer. Erstarrt: Sie stehen still, Schüsse verletzen sie trotzdem",
      "Los dinosaurios se mueven más rápido o más despacio. Congelados: se quedan quietos, los disparos les siguen haciendo daño",
      "Les dinosaures se déplacent plus vite ou plus lentement. Figés : ils restent immobiles, les tirs les blessent toujours",
      "Os dinossauros se movem mais rápido ou mais devagar. Congelados: ficam parados, os tiros ainda os ferem",
      "恐竜の動きを速くまたは遅くします。停止:その場で止まり、攻撃は通常どおり効きます",
      "恐龙移动更快或更慢。静止：原地不动，射击依然能伤到它们",
      "I dinosauri si muovono più veloci o più lenti. Immobili: restano fermi, i colpi li feriscono comunque",
      "تتحرك الديناصورات أسرع أو أبطأ. متجمدة: تقف ثابتة، وما زالت الطلقات تصيبها" },
    { "Up to ten times as many dinosaurs in every room, of the kinds already there. A room has places for 10 creatures: as many come as fit",
      "До десяти раз больше динозавров в каждой комнате, тех же видов, что там есть. В комнате 10 мест для существ: придёт столько, сколько поместится",
      "Bis zu zehnmal so viele Dinosaurier in jedem Raum, von den Arten, die dort schon sind. Ein Raum hat Platz für 10 Kreaturen: Es kommen so viele, wie passen",
      "Hasta diez veces más dinosaurios en cada sala, de los tipos que ya hay allí. Una sala tiene sitio para 10 criaturas: aparecen tantas como quepan",
      "Jusqu'à dix fois plus de dinosaures dans chaque pièce, des types déjà présents. Une pièce a de la place pour 10 créatures : il en vient autant qu'il en tient",
      "Até dez vezes mais dinossauros em cada sala, dos tipos que já estão lá. Uma sala tem lugar para 10 criaturas: aparecem quantas couberem",
      "各部屋の恐竜を最大10倍に。種類はその部屋にいるものと同じです。1部屋に入る生き物は10体までで、入るだけ現れます",
      "每个房间的恐龙最多变为十倍，种类与房间原有的相同。一个房间最多容纳10个生物：能容纳多少就出现多少",
      "Fino a dieci volte i dinosauri in ogni stanza, dei tipi già presenti. Una stanza ha posto per 10 creature: ne arrivano quante ne entrano",
      "حتى عشرة أضعاف عدد الديناصورات في كل غرفة، من الأنواع الموجودة فيها. تتسع الغرفة لعشرة مخلوقات: يظهر منها ما يتسع له المكان" },
    { "How hard the dinosaurs hit Regina when Health is As in Game",
      "Сила ударов динозавров по Регине, когда «Здоровье» - «Как в игре»",
      "Wie stark die Dinosaurier Regina treffen, wenn Gesundheit auf Wie im Spiel steht",
      "La fuerza con que los dinosaurios golpean a Regina cuando Salud está en Como en el juego",
      "La force des coups des dinosaures sur Regina quand Santé est sur Comme dans le jeu",
      "A força com que os dinossauros atingem Regina quando Saúde está em Como no jogo",
      "体力が「ゲームどおり」のとき、恐竜の攻撃がレジーナに与える強さ",
      "生命值为“与游戏相同”时，恐龙对瑞吉娜的攻击强度",
      "Quanto forte i dinosauri colpiscono Regina quando Salute è su Come nel gioco",
      "قوة ضربات الديناصورات على ريجينا عندما تكون الصحة «كما في اللعبة»" },
    { "A share of full health that comes back by itself every second. 1%: empty to full in 100 seconds",
      "Доля полного здоровья, которая прибывает сама каждую секунду. 1% - от нуля до полного за 100 секунд",
      "Ein Anteil der vollen Gesundheit, der jede Sekunde von selbst zurückkommt. 1%: von leer bis voll in 100 Sekunden",
      "Una parte de la salud total que se recupera sola cada segundo. 1%: de vacía a llena en 100 segundos",
      "Une part de la santé maximale qui revient d'elle-même chaque seconde. 1 % : de vide à pleine en 100 secondes",
      "Uma parte da saúde total que volta sozinha a cada segundo. 1%: de vazia a cheia em 100 segundos",
      "最大体力のうち毎秒自動で回復する割合。1%なら空から満タンまで100秒",
      "每秒自动恢复的满生命值比例。1%：从零到满需要100秒",
      "Una parte della salute piena che torna da sola ogni secondo. 1%: da vuota a piena in 100 secondi",
      "نسبة من الصحة الكاملة تعود تلقائيا كل ثانية. 1%: من الصفر إلى الامتلاء في 100 ثانية" },
    { "Regina never bleeds",
      "Регина никогда не истекает кровью",
      "Regina blutet nie",
      "Regina nunca sangra",
      "Regina ne saigne jamais",
      "Regina nunca sangra",
      "レジーナは出血しません",
      "瑞吉娜永不出血",
      "Regina non sanguina mai",
      "لا تنزف ريجينا أبدا" },
    { "Regina's health as a bar in the top left corner of the screen. After Damage: it appears when she is hurt and hides 5 seconds later",
      "Здоровье Регины - шкалой в левом верхнем углу экрана. После урона: шкала видна, когда Регину ранят, и прячется через 5 секунд",
      "Reginas Gesundheit als Leiste in der oberen linken Ecke des Bildschirms. Nach Schaden: erscheint, wenn sie verletzt wird, und verschwindet nach 5 Sekunden",
      "La salud de Regina como una barra en la esquina superior izquierda de la pantalla. Tras el daño: aparece cuando la hieren y se oculta a los 5 segundos",
      "La santé de Regina sous forme de barre dans le coin supérieur gauche de l'écran. Après dégâts : apparaît quand elle est blessée et disparaît 5 secondes plus tard",
      "A saúde de Regina como uma barra no canto superior esquerdo da tela. Após dano: aparece quando ela é ferida e some 5 segundos depois",
      "レジーナの体力を画面左上にゲージで表示。ダメージ後: 傷を負うと表示され、5秒後に消える",
      "在屏幕左上角以条形显示瑞吉娜的生命值。受伤后：她受伤时显示，5秒后隐藏",
      "La salute di Regina come barra nell'angolo in alto a sinistra dello schermo. Dopo il danno: appare quando viene ferita e sparisce dopo 5 secondi",
      "صحة ريجينا كشريط في الزاوية العلوية اليسرى من الشاشة. بعد الضرر: يظهر عندما تصاب ويختفي بعد 5 ثوان" },
    { "Walking and running faster or slower",
      "Ходьба и бег быстрее или медленнее",
      "Gehen und Laufen schneller oder langsamer",
      "Caminar y correr más rápido o más despacio",
      "Marche et course plus rapides ou plus lentes",
      "Andar e correr mais rápido ou mais devagar",
      "歩きと走りの速さを上げ下げします",
      "行走和奔跑更快或更慢",
      "Camminata e corsa più veloci o più lente",
      "المشي والجري أسرع أو أبطأ" },
    { "The game's own costumes, usually opened by finishing it. Takes effect in the next room",
      "Костюмы самой игры, обычно открываются прохождением. Действует со следующей комнаты",
      "Die Kostüme des Spiels, sonst erst nach dem Durchspielen frei. Wirkt ab dem nächsten Raum",
      "Los trajes del propio juego, que suelen desbloquearse al terminarlo. Se aplica en la siguiente sala",
      "Les costumes du jeu, d'habitude débloqués en le terminant. Prend effet dans la pièce suivante",
      "Os trajes do próprio jogo, normalmente liberados ao terminá-lo. Vale a partir da próxima sala",
      "ゲーム本来のコスチューム(通常はクリアで解放)。次の部屋から反映されます",
      "游戏自带的服装，通常通关后解锁。从下一个房间起生效",
      "I costumi del gioco, di solito sbloccati finendolo. Ha effetto dalla stanza successiva",
      "أزياء اللعبة نفسها، وتفتح عادة بإنهائها. يسري من الغرفة التالية" },
    { "Another hero's look with Regina's moves. Takes effect in the next room",
      "Облик другого героя с движениями Регины. Действует со следующей комнаты",
      "Das Aussehen einer anderen Figur mit Reginas Bewegungen. Wirkt ab dem nächsten Raum",
      "El aspecto de otro personaje con los movimientos de Regina. Se aplica en la siguiente sala",
      "L'apparence d'un autre héros avec les mouvements de Regina. Prend effet dans la pièce suivante",
      "A aparência de outro herói com os movimentos de Regina. Vale a partir da próxima sala",
      "レジーナの動きのまま別のキャラクターの外見になります。次の部屋から反映されます",
      "以瑞吉娜的动作使用另一名角色的外观。从下一个房间起生效",
      "L'aspetto di un altro personaggio con le mosse di Regina. Ha effetto dalla stanza successiva",
      "مظهر شخصية أخرى بحركات ريجينا. يسري من الغرفة التالية" },
    { "Dinosaurs do not notice Regina and cannot find her. The Tyrannosaurus still sees her",
      "Динозавры не замечают Регину и не могут её найти. Тиранозавр всё равно её видит",
      "Dinosaurier bemerken Regina nicht und finden sie nicht. Der Tyrannosaurus sieht sie trotzdem",
      "Los dinosaurios no notan a Regina y no pueden encontrarla. El tiranosaurio la sigue viendo",
      "Les dinosaures ne remarquent pas Regina et ne la trouvent pas. Le tyrannosaure la voit quand même",
      "Os dinossauros não percebem Regina e não conseguem encontrá-la. O tiranossauro ainda a vê",
      "恐竜はレジーナに気づかず、見つけることもできません。ティラノサウルスには見えています",
      "恐龙不会发现瑞吉娜，也找不到她。霸王龙仍能看见她",
      "I dinosauri non notano Regina e non riescono a trovarla. Il tirannosauro la vede comunque",
      "لا تلاحظ الديناصورات ريجينا ولا تستطيع العثور عليها. أما التيرانوصور فيراها" },
    { "Shots do not use up ammo",
      "Выстрелы не тратят патроны",
      "Schüsse verbrauchen keine Munition",
      "Los disparos no gastan munición",
      "Les tirs ne consomment pas de munitions",
      "Os tiros não gastam munição",
      "撃っても弾薬が減りません",
      "射击不消耗弹药",
      "I colpi non consumano munizioni",
      "لا يستهلك إطلاق النار الذخيرة" },
    { "The magazine stays full; the ammo in the bag is used up as usual",
      "Магазин всегда полон; патроны в сумке тратятся как обычно",
      "Das Magazin bleibt voll; die Munition in der Tasche wird wie gewohnt verbraucht",
      "El cargador se mantiene lleno; la munición de la bolsa se gasta como siempre",
      "Le chargeur reste plein ; les munitions du sac s'épuisent comme d'habitude",
      "O pente continua cheio; a munição da bolsa é gasta como sempre",
      "マガジンは常に満タン。バッグの弾薬は通常どおり減ります",
      "弹匣始终满载；包里的弹药照常消耗",
      "Il caricatore resta pieno; le munizioni nella borsa si consumano come al solito",
      "يبقى المخزن ممتلئا، وتستهلك الذخيرة في الحقيبة كالمعتاد" },
    { "An enemy falls from the first hit. The Tyrannosaurus scenes stay as in the game",
      "Враг падает с первого попадания. Сцены с тиранозавром - как в игре",
      "Ein Gegner fällt beim ersten Treffer. Die Szenen mit dem Tyrannosaurus bleiben wie im Spiel",
      "Un enemigo cae al primer impacto. Las escenas del tiranosaurio siguen como en el juego",
      "Un ennemi tombe au premier coup. Les scènes du tyrannosaure restent comme dans le jeu",
      "Um inimigo cai no primeiro acerto. As cenas do tiranossauro continuam como no jogo",
      "敵は最初の一撃で倒れます。ティラノサウルスの場面はゲームどおりです",
      "敌人中一枪即倒。霸王龙的场景保持原样",
      "Un nemico cade al primo colpo. Le scene del tirannosauro restano come nel gioco",
      "يسقط العدو من أول إصابة. تبقى مشاهد التيرانوصور كما في اللعبة" },
    { "Shooting without pauses between shots",
      "Стрельба без пауз между выстрелами",
      "Schießen ohne Pausen zwischen den Schüssen",
      "Disparos sin pausas entre uno y otro",
      "Tir sans pause entre les coups",
      "Tiros sem pausas entre eles",
      "射撃の間隔なしで撃ち続けます",
      "射击之间没有停顿",
      "Spari senza pause tra un colpo e l'altro",
      "إطلاق النار دون توقف بين الطلقات" },
    { "How many times faster Regina raises, aims, fires and lowers her weapon",
      "Во сколько раз быстрее Регина поднимает оружие, целится, стреляет и опускает его",
      "Um das Wievielfache schneller Regina die Waffe hebt, zielt, feuert und senkt",
      "Cuántas veces más rápido Regina levanta el arma, apunta, dispara y la baja",
      "Combien de fois plus vite Regina lève son arme, vise, tire et la baisse",
      "Quantas vezes mais rápido Regina levanta a arma, mira, atira e a abaixa",
      "レジーナが武器を構え、狙い、撃ち、下ろす動作を何倍速くするか",
      "瑞吉娜举枪、瞄准、射击和放下武器的速度提高几倍",
      "Quante volte più velocemente Regina alza l'arma, mira, spara e la abbassa",
      "كم مرة أسرع ترفع ريجينا سلاحها وتصوب وتطلق النار وتخفضه" },
    { "All: every weapon at once. Best Only: just the fully upgraded handgun, shotgun and grenade gun, they replace the others. Weapons stay when it is off",
      "Всё - сразу всё оружие. Только лучшее - только полностью улучшенные пистолет, дробовик и гранатомёт, они заменяют остальные. После выключения оружие остаётся",
      "Alle: sofort jede Waffe. Nur die besten: nur die voll aufgerüstete Pistole, Schrotflinte und der Granatwerfer, sie ersetzen die anderen. Ausgeschaltet bleiben die Waffen",
      "Todas: todas las armas de una vez. Solo las mejores: solo la pistola, la escopeta y el lanzagranadas totalmente mejorados, que sustituyen a los demás. Al desactivarlo, las armas se quedan",
      "Toutes : toutes les armes d'un coup. Les meilleures : seulement le pistolet, le fusil à pompe et le lance-grenades entièrement améliorés, qui remplacent les autres. Désactivé, les armes restent",
      "Todas: todas as armas de uma vez. Só as melhores: só a pistola, a espingarda e o lança-granadas totalmente melhorados, que substituem as outras. Ao desligar, as armas ficam",
      "すべて:全武器がすぐ手に入ります。最強のみ:完全に強化したハンドガン、ショットガン、グレネードガンだけになり、他の武器と置き換わります。オフにしても武器はそのまま",
      "全部：立即获得所有武器。仅最强：只保留完全强化的手枪、霰弹枪和榴弹枪，替换其他武器。关闭后武器保留",
      "Tutte: subito ogni arma. Solo le migliori: solo pistola, fucile e lanciagranate completamente potenziati, che sostituiscono gli altri. Spegnendolo le armi restano",
      "الكل: كل الأسلحة فورا. الأفضل فقط: المسدس والبندقية وقاذف القنابل بكامل التحسينات فقط، وتحل محل غيرها. عند الإيقاف تبقى الأسلحة" },
    { "The game's bonus for three clears: endless grenades for the grenade gun go into the bag now",
      "Бонус игры за три прохождения: бесконечные гранаты для гранатомёта кладутся в сумку сейчас",
      "Der Bonus des Spiels für drei Durchgänge: endlose Granaten für den Granatwerfer kommen sofort in die Tasche",
      "El premio del juego por tres partidas completadas: granadas infinitas para el lanzagranadas, ya en la bolsa",
      "Le bonus du jeu pour trois parties terminées : des grenades infinies pour le lance-grenades, tout de suite dans le sac",
      "O bônus do jogo por três zeradas: granadas infinitas para o lança-granadas, já na bolsa",
      "3回クリアの特典:グレネードガン用の無限グレネードをすぐにバッグへ入れます",
      "游戏通关三次的奖励：榴弹枪用的无限榴弹立即放进包里",
      "Il premio del gioco per tre partite finite: granate infinite per il lanciagranate, subito nella borsa",
      "مكافأة اللعبة لإنهائها ثلاث مرات: قنابل لا نهائية لقاذف القنابل توضع في الحقيبة فورا" },
    { "How much ammo a pickup gives, and the first contents of emergency boxes. Not what you put in, not mixing",
      "Сколько патронов даёт находка, и первое содержимое аварийных ящиков. Не то, что положили сами, и не смешивание",
      "Wie viel Munition ein Fund bringt, und der erste Inhalt der Notfallkisten. Nicht Eingelagertes, nicht Mischen",
      "Cuánta munición da cada hallazgo y el contenido inicial de las cajas de emergencia. No lo que guardes ni las mezclas",
      "Combien de munitions donne un ramassage, et le contenu initial des boîtes d'urgence. Pas ce que vous y rangez, ni les mélanges",
      "Quanta munição cada coleta dá, e o conteúdo inicial das caixas de emergência. Não o que você guardou, nem misturas",
      "拾うたびに得られる弾数と、非常用ボックスの最初の中身。自分で入れた物と調合は含みません",
      "每次拾取获得的弹药量，以及应急箱的初始内容。不含自己存入的物品和混合",
      "Quante munizioni dà ogni raccolta e il contenuto iniziale delle casse di emergenza. Non ciò che depositi né le miscele",
      "كمية الذخيرة من كل التقاط والمحتوى الأول لصناديق الطوارئ. لا يشمل ما تضعه بنفسك ولا الخلط" },
    { "How much med paks heal",
      "Сколько лечат аптечки",
      "Wie viel die Medipacks heilen",
      "Cuánto curan los botiquines",
      "Combien soignent les trousses de soins",
      "Quanto os kits médicos curam",
      "救急キットの回復量",
      "急救包的治疗量",
      "Quanto curano i kit medici",
      "مقدار ما تعالجه الحقائب الطبية" },
    { "Med paks, hemostats and resuscitations stay after use. Mixing still uses them up",
      "Аптечки, гемостатики и реанимации остаются после использования. Смешивание их тратит",
      "Medipacks, Blutstiller und Wiederbelebungen bleiben nach dem Gebrauch erhalten. Beim Mischen werden sie verbraucht",
      "Los botiquines, hemostáticos y reanimaciones se conservan tras usarlos. Al mezclarlos se gastan",
      "Les trousses de soins, hémostatiques et réanimations restent après usage. Les mélanger les consomme",
      "Kits médicos, hemostáticos e ressuscitações continuam após o uso. Misturá-los os gasta",
      "救急キット、止血剤、蘇生剤は使ってもなくなりません。調合すると消費します",
      "急救包、止血剂和复苏剂用后仍保留。混合时照常消耗",
      "Kit medici, emostatici e rianimazioni restano dopo l'uso. Mescolarli li consuma",
      "تبقى الحقائب الطبية ومواد وقف النزيف والإنعاش بعد استعمالها. الخلط يستهلكها" },
    { "Emergency boxes open without a plug",
      "Аварийные ящики открываются без штекера",
      "Notfallkisten öffnen sich ohne Stecker",
      "Las cajas de emergencia se abren sin enchufe",
      "Les boîtes d'urgence s'ouvrent sans prise",
      "As caixas de emergência abrem sem plugue",
      "非常用ボックスがプラグなしで開きます",
      "应急箱无需插头即可打开",
      "Le casse di emergenza si aprono senza spina",
      "تفتح صناديق الطوارئ دون قابس" },
    { "Every map of the facility at once",
      "Все карты комплекса сразу",
      "Alle Karten der Anlage sofort",
      "Todos los mapas de las instalaciones de una vez",
      "Toutes les cartes du complexe d'un coup",
      "Todos os mapas das instalações de uma vez",
      "施設の全マップをすぐに入手します",
      "立即获得设施的全部地图",
      "Tutte le mappe della struttura subito",
      "كل خرائط المنشأة دفعة واحدة" },
    { "Multiplies Ammo per Pickup for handgun bullets",
      "Умножает «Патронов с находки» для патронов пистолета",
      "Multipliziert Munition pro Fund für Pistolenmunition",
      "Multiplica Munición por hallazgo para las balas de pistola",
      "Multiplie Munitions par ramassage pour les balles de pistolet",
      "Multiplica Munição por coleta para balas de pistola",
      "「拾得時の弾数」にさらに掛ける倍率(ハンドガンの弾)",
      "手枪子弹在“每次拾取弹药”基础上的倍率",
      "Moltiplica Munizioni per raccolta per i proiettili per pistola",
      "يضاعف «الذخيرة لكل التقاط» لرصاص المسدس" },
    { "Multiplies Ammo per Pickup for shotgun shells",
      "Умножает «Патронов с находки» для патронов дробовика",
      "Multipliziert Munition pro Fund für Schrotpatronen",
      "Multiplica Munición por hallazgo para los cartuchos de escopeta",
      "Multiplie Munitions par ramassage pour les cartouches de fusil à pompe",
      "Multiplica Munição por coleta para cartuchos de espingarda",
      "「拾得時の弾数」にさらに掛ける倍率(ショットガンの弾)",
      "霰弹枪子弹在“每次拾取弹药”基础上的倍率",
      "Moltiplica Munizioni per raccolta per le cartucce per fucile",
      "يضاعف «الذخيرة لكل التقاط» لخراطيش البندقية" },
    { "Multiplies Ammo per Pickup for grenades",
      "Умножает «Патронов с находки» для гранат",
      "Multipliziert Munition pro Fund für Granaten",
      "Multiplica Munición por hallazgo para las granadas",
      "Multiplie Munitions par ramassage pour les grenades",
      "Multiplica Munição por coleta para granadas",
      "「拾得時の弾数」にさらに掛ける倍率(グレネード弾)",
      "榴弹在“每次拾取弹药”基础上的倍率",
      "Moltiplica Munizioni per raccolta per le granate",
      "يضاعف «الذخيرة لكل التقاط» للقنابل" },
    { "Multiplies Ammo per Pickup for darts",
      "Умножает «Патронов с находки» для дротиков",
      "Multipliziert Munition pro Fund für Pfeile",
      "Multiplica Munición por hallazgo para los dardos",
      "Multiplie Munitions par ramassage pour les fléchettes",
      "Multiplica Munição por coleta para dardos",
      "「拾得時の弾数」にさらに掛ける倍率(ダート)",
      "飞镖在“每次拾取弹药”基础上的倍率",
      "Moltiplica Munizioni per raccolta per i dardi",
      "يضاعف «الذخيرة لكل التقاط» للسهام" },
    { "The chance that a dinosaur appears where the game puts it. 0%: no dinosaurs, the scripted scenes stay",
      "Шанс, что динозавр появится там, где его ставит игра. 0% - динозавров нет, сцены по сценарию остаются",
      "Die Chance, dass ein Dinosaurier dort erscheint, wo das Spiel ihn hinsetzt. 0%: keine Dinosaurier, die Skriptszenen bleiben",
      "La probabilidad de que un dinosaurio aparezca donde lo pone el juego. 0%: sin dinosaurios, las escenas del guion se mantienen",
      "La chance qu'un dinosaure apparaisse là où le jeu le place. 0 % : aucun dinosaure, les scènes scénarisées restent",
      "A chance de um dinossauro aparecer onde o jogo o coloca. 0%: sem dinossauros, as cenas do roteiro continuam",
      "ゲームが恐竜を配置する場所に恐竜が現れる確率。0%:恐竜は出ません(イベントシーンはそのまま)",
      "恐龙在游戏安排的位置出现的几率。0%：没有恐龙，剧情场景保留",
      "La probabilità che un dinosauro compaia dove lo mette il gioco. 0%: niente dinosauri, le scene scriptate restano",
      "فرصة ظهور الديناصور حيث تضعه اللعبة. 0%: لا ديناصورات، وتبقى المشاهد المكتوبة" },
    { "Dinosaurs move faster or slower",
      "Динозавры двигаются быстрее или медленнее",
      "Dinosaurier bewegen sich schneller oder langsamer",
      "Los dinosaurios se mueven más rápido o más despacio",
      "Les dinosaures se déplacent plus vite ou plus lentement",
      "Os dinossauros se movem mais rápido ou mais devagar",
      "恐竜の動きを速くまたは遅くします",
      "恐龙移动更快或更慢",
      "I dinosauri si muovono più veloci o più lenti",
      "تتحرك الديناصورات أسرع أو أبطأ" },
    { "Whether dinosaurs follow Regina into the next room. Always: every dinosaur chasing her goes through the door",
      "Идут ли динозавры за Региной в следующую комнату. Всегда - каждый динозавр, который её преследует, проходит в дверь",
      "Ob Dinosaurier Regina in den nächsten Raum folgen. Immer: Jeder Dinosaurier, der sie jagt, kommt durch die Tür",
      "Si los dinosaurios siguen a Regina a la siguiente sala. Siempre: todo dinosaurio que la persigue cruza la puerta",
      "Si les dinosaures suivent Regina dans la pièce suivante. Toujours : chaque dinosaure qui la poursuit passe la porte",
      "Se os dinossauros seguem Regina até a próxima sala. Sempre: todo dinossauro que a persegue passa pela porta",
      "恐竜がレジーナを追って次の部屋に来るかどうか。常に:追ってくる恐竜はすべてドアを越えてきます",
      "恐龙是否跟随瑞吉娜进入下一个房间。总是：所有追击她的恐龙都会穿过门",
      "Se i dinosauri seguono Regina nella stanza successiva. Sempre: ogni dinosauro che la insegue passa dalla porta",
      "هل تتبع الديناصورات ريجينا إلى الغرفة التالية. دائما: كل ديناصور يطاردها يعبر الباب" },
    { "Dinosaurs stand still; shots still hurt them",
      "Динозавры стоят на месте; выстрелы их по-прежнему ранят",
      "Dinosaurier stehen still; Schüsse verletzen sie trotzdem",
      "Los dinosaurios se quedan quietos; los disparos les siguen haciendo daño",
      "Les dinosaures restent immobiles ; les tirs les blessent toujours",
      "Os dinossauros ficam parados; os tiros ainda os ferem",
      "恐竜はその場で止まります。攻撃は通常どおり効きます",
      "恐龙原地不动；射击依然能伤到它们",
      "I dinosauri restano fermi; i colpi li feriscono comunque",
      "تقف الديناصورات ثابتة، وما زالت الطلقات تصيبها" },
    { "Countdowns stand still, in Operation Wipe Out too",
      "Отсчёты стоят, в Operation Wipe Out тоже",
      "Countdowns bleiben stehen, auch in Operation Wipe Out",
      "Las cuentas atrás se detienen, también en Operation Wipe Out",
      "Les comptes à rebours s'arrêtent, dans Operation Wipe Out aussi",
      "As contagens regressivas param, também em Operation Wipe Out",
      "カウントダウンが止まります。Operation Wipe Outでも有効です",
      "倒计时停止，Operation Wipe Out中也一样",
      "I conti alla rovescia si fermano, anche in Operation Wipe Out",
      "تتوقف العدادات التنازلية، وفي Operation Wipe Out أيضا" },
    { "The play time of the ranking stands still",
      "Время игры для рейтинга стоит",
      "Die Spielzeit für die Wertung bleibt stehen",
      "El tiempo de juego del ranking se detiene",
      "Le temps de jeu du classement s'arrête",
      "O tempo de jogo do ranking para",
      "ランク評価のプレイ時間が止まります",
      "评级用的游戏时间停止",
      "Il tempo di gioco della valutazione si ferma",
      "يتوقف وقت اللعب المحسوب في التقييم" },
    { "The offer to save at every door",
      "Предложение сохраниться у каждой двери",
      "Das Angebot zu speichern an jeder Tür",
      "La opción de guardar en cada puerta",
      "La proposition de sauvegarder à chaque porte",
      "A oferta de salvar em cada porta",
      "すべてのドアでセーブを選べます",
      "每扇门前都可以存档",
      "La proposta di salvare a ogni porta",
      "عرض الحفظ عند كل باب" },
    { "A new game offers every costume, Operation Wipe Out and endless grenades, as after the clears. Your own unlocks stay as they are",
      "Новая игра предлагает все костюмы, Operation Wipe Out и бесконечные гранаты, как после прохождений. Свои открытия не меняются",
      "Ein neues Spiel bietet alle Kostüme, Operation Wipe Out und endlose Granaten, wie nach dem Durchspielen. Deine Freischaltungen bleiben",
      "Una partida nueva ofrece todos los trajes, Operation Wipe Out y granadas infinitas, como tras completar el juego. Tus desbloqueos no cambian",
      "Une nouvelle partie propose tous les costumes, Operation Wipe Out et des grenades infinies, comme après avoir fini le jeu. Vos déblocages restent",
      "Um jogo novo oferece todos os trajes, Operation Wipe Out e granadas infinitas, como depois de zerar. Seus desbloqueios não mudam",
      "ニューゲームで全コスチューム、Operation Wipe Out、無限グレネードをクリア後と同じく選べます。自分の解放状況は変わりません",
      "新游戏可选所有服装、Operation Wipe Out和无限榴弹，如同通关后一样。你自己的解锁不变",
      "Una nuova partita offre tutti i costumi, Operation Wipe Out e granate infinite, come dopo aver finito il gioco. I tuoi sblocchi restano",
      "تتيح اللعبة الجديدة كل الأزياء وOperation Wipe Out والقنابل اللانهائية، كما بعد إنهاء اللعبة. تبقى إنجازاتك المفتوحة كما هي" },
    /* 01.11.2026 вечер: CHEATS - ползунки по видам и по оружию, Dinosaur Health, Dinosaur Count, Random Items */
    { "Damage from Raptors",
      "Урон от рапторов",
      "Schaden durch Raptoren",
      "Daño de los raptores",
      "Dégâts des raptors",
      "Dano dos raptores",
      "ラプトルからのダメージ",
      "迅猛龙造成的伤害",
      "Danni dai raptor",
      "الضرر من الرابتورات" },
    { "Damage from Pteranodons",
      "Урон от птеранодонов",
      "Schaden durch Pteranodons",
      "Daño de los pteranodontes",
      "Dégâts des ptéranodons",
      "Dano dos pteranodontes",
      "プテラノドンからのダメージ",
      "无齿翼龙造成的伤害",
      "Danni dagli pteranodonti",
      "الضرر من البتيرانودونات" },
    { "Damage from the Tyrannosaurus",
      "Урон от тиранозавра",
      "Schaden durch den Tyrannosaurus",
      "Daño del tiranosaurio",
      "Dégâts du tyrannosaure",
      "Dano do tiranossauro",
      "ティラノサウルスからのダメージ",
      "霸王龙造成的伤害",
      "Danni dal tirannosauro",
      "الضرر من التيرانوصور" },
    { "Damage from the Therizinosaurus",
      "Урон от теризинозавра",
      "Schaden durch den Therizinosaurus",
      "Daño del terizinosaurio",
      "Dégâts du thérizinosaure",
      "Dano do terizinossauro",
      "テリジノサウルスからのダメージ",
      "镰刀龙造成的伤害",
      "Danni dal terizinosauro",
      "الضرر من الثيريزينوصور" },
    { "Damage from Compsognathus",
      "Урон от компсогнатов",
      "Schaden durch Compsognathus",
      "Daño de los compsognatos",
      "Dégâts des compsognathes",
      "Dano dos compsognatos",
      "コンプソグナトゥスからのダメージ",
      "美颌龙造成的伤害",
      "Danni dai compsognati",
      "الضرر من الكومبسوجناثوس" },
    { "Handgun Damage",
      "Урон пистолета",
      "Pistolenschaden",
      "Daño de la pistola",
      "Dégâts du pistolet",
      "Dano da pistola",
      "ハンドガンのダメージ",
      "手枪伤害",
      "Danni della pistola",
      "ضرر المسدس" },
    { "Shotgun Damage",
      "Урон дробовика",
      "Schrotflintenschaden",
      "Daño de la escopeta",
      "Dégâts du fusil à pompe",
      "Dano da espingarda",
      "ショットガンのダメージ",
      "霰弹枪伤害",
      "Danni del fucile",
      "ضرر البندقية" },
    { "Grenade Gun Damage",
      "Урон гранатомёта",
      "Granatwerferschaden",
      "Daño del lanzagranadas",
      "Dégâts du lance-grenades",
      "Dano do lança-granadas",
      "グレネードガンのダメージ",
      "榴弹枪伤害",
      "Danni del lanciagranate",
      "ضرر قاذف القنابل" },
    { "Dart Damage",
      "Урон дротиков",
      "Pfeilschaden",
      "Daño de los dardos",
      "Dégâts des fléchettes",
      "Dano dos dardos",
      "ダートのダメージ",
      "飞镖伤害",
      "Danni dei dardi",
      "ضرر السهام" },
    { "Random Items",
      "Случайные предметы",
      "Zufällige Gegenstände",
      "Objetos aleatorios",
      "Objets aléatoires",
      "Itens aleatórios",
      "ランダムアイテム",
      "随机物品",
      "Oggetti casuali",
      "عناصر عشوائية" },
    { "Dinosaur Health",
      "Здоровье динозавров",
      "Dinosaurier-Gesundheit",
      "Salud de los dinosaurios",
      "Santé des dinosaures",
      "Saúde dos dinossauros",
      "恐竜の体力",
      "恐龙生命值",
      "Salute dei dinosauri",
      "صحة الديناصورات" },
    { "Raptor Health",
      "Здоровье рапторов",
      "Raptoren-Gesundheit",
      "Salud de los raptores",
      "Santé des raptors",
      "Saúde dos raptores",
      "ラプトルの体力",
      "迅猛龙生命值",
      "Salute dei raptor",
      "صحة الرابتورات" },
    { "Pteranodon Health",
      "Здоровье птеранодонов",
      "Pteranodon-Gesundheit",
      "Salud de los pteranodontes",
      "Santé des ptéranodons",
      "Saúde dos pteranodontes",
      "プテラノドンの体力",
      "无齿翼龙生命值",
      "Salute degli pteranodonti",
      "صحة البتيرانودونات" },
    { "Tyrannosaurus Health",
      "Здоровье тиранозавра",
      "Tyrannosaurus-Gesundheit",
      "Salud del tiranosaurio",
      "Santé du tyrannosaure",
      "Saúde do tiranossauro",
      "ティラノサウルスの体力",
      "霸王龙生命值",
      "Salute del tirannosauro",
      "صحة التيرانوصور" },
    { "Therizinosaurus Health",
      "Здоровье теризинозавра",
      "Therizinosaurus-Gesundheit",
      "Salud del terizinosaurio",
      "Santé du thérizinosaure",
      "Saúde do terizinossauro",
      "テリジノサウルスの体力",
      "镰刀龙生命值",
      "Salute del terizinosauro",
      "صحة الثيريزينوصور" },
    { "Compsognathus Health",
      "Здоровье компсогнатов",
      "Compsognathus-Gesundheit",
      "Salud de los compsognatos",
      "Santé des compsognathes",
      "Saúde dos compsognatos",
      "コンプソグナトゥスの体力",
      "美颌龙生命值",
      "Salute dei compsognati",
      "صحة الكومبسوجناثوس" },
    { "Health Bars",
      "Шкалы здоровья",
      "Gesundheitsleisten",
      "Barras de salud",
      "Barres de santé",
      "Barras de saúde",
      "体力ゲージ",
      "生命条",
      "Barre della salute",
      "أشرطة الصحة" },
    { "Dinosaur Count",
      "Число динозавров",
      "Anzahl der Dinosaurier",
      "Cantidad de dinosaurios",
      "Nombre de dinosaures",
      "Quantidade de dinossauros",
      "恐竜の数",
      "恐龙数量",
      "Numero di dinosauri",
      "عدد الديناصورات" },
    { "x2", "x2", "x2", "x2", "x2", "x2", "2倍", "2倍", "x2", "x2" },
    { "x3", "x3", "x3", "x3", "x3", "x3", "3倍", "3倍", "x3", "x3" },
    { "Multiplies Damage Taken for raptor attacks",
      "Умножает «Получаемый урон» для ударов рапторов",
      "Multipliziert Erlittener Schaden für Angriffe der Raptoren",
      "Multiplica Daño recibido para los ataques de los raptores",
      "Multiplie Dégâts subis pour les attaques des raptors",
      "Multiplica Dano recebido para os ataques dos raptores",
      "「被ダメージ」にさらに掛ける倍率(ラプトルの攻撃)",
      "迅猛龙攻击在“受到的伤害”基础上的倍率",
      "Moltiplica Danni subiti per gli attacchi dei raptor",
      "يضاعف «الضرر المتلقى» لهجمات الرابتورات" },
    { "Multiplies Damage Taken for pteranodon attacks",
      "Умножает «Получаемый урон» для ударов птеранодонов",
      "Multipliziert Erlittener Schaden für Angriffe der Pteranodons",
      "Multiplica Daño recibido para los ataques de los pteranodontes",
      "Multiplie Dégâts subis pour les attaques des ptéranodons",
      "Multiplica Dano recebido para os ataques dos pteranodontes",
      "「被ダメージ」にさらに掛ける倍率(プテラノドンの攻撃)",
      "无齿翼龙攻击在“受到的伤害”基础上的倍率",
      "Moltiplica Danni subiti per gli attacchi degli pteranodonti",
      "يضاعف «الضرر المتلقى» لهجمات البتيرانودونات" },
    { "Multiplies Damage Taken for Tyrannosaurus attacks",
      "Умножает «Получаемый урон» для ударов тиранозавра",
      "Multipliziert Erlittener Schaden für Angriffe des Tyrannosaurus",
      "Multiplica Daño recibido para los ataques del tiranosaurio",
      "Multiplie Dégâts subis pour les attaques du tyrannosaure",
      "Multiplica Dano recebido para os ataques do tiranossauro",
      "「被ダメージ」にさらに掛ける倍率(ティラノサウルスの攻撃)",
      "霸王龙攻击在“受到的伤害”基础上的倍率",
      "Moltiplica Danni subiti per gli attacchi del tirannosauro",
      "يضاعف «الضرر المتلقى» لهجمات التيرانوصور" },
    { "Multiplies Damage Taken for Therizinosaurus attacks",
      "Умножает «Получаемый урон» для ударов теризинозавра",
      "Multipliziert Erlittener Schaden für Angriffe des Therizinosaurus",
      "Multiplica Daño recibido para los ataques del terizinosaurio",
      "Multiplie Dégâts subis pour les attaques du thérizinosaure",
      "Multiplica Dano recebido para os ataques do terizinossauro",
      "「被ダメージ」にさらに掛ける倍率(テリジノサウルスの攻撃)",
      "镰刀龙攻击在“受到的伤害”基础上的倍率",
      "Moltiplica Danni subiti per gli attacchi del terizinosauro",
      "يضاعف «الضرر المتلقى» لهجمات الثيريزينوصور" },
    { "Multiplies Damage Taken for compsognathus attacks",
      "Умножает «Получаемый урон» для ударов компсогнатов",
      "Multipliziert Erlittener Schaden für Angriffe der Compsognathus",
      "Multiplica Daño recibido para los ataques de los compsognatos",
      "Multiplie Dégâts subis pour les attaques des compsognathes",
      "Multiplica Dano recebido para os ataques dos compsognatos",
      "「被ダメージ」にさらに掛ける倍率(コンプソグナトゥスの攻撃)",
      "美颌龙攻击在“受到的伤害”基础上的倍率",
      "Moltiplica Danni subiti per gli attacchi dei compsognati",
      "يضاعف «الضرر المتلقى» لهجمات الكومبسوجناثوس" },
    { "How hard every shot of Regina hits: bullets, shells and grenades",
      "Сила каждого выстрела Регины: пули, дробь и гранаты",
      "Wie stark jeder Schuss von Regina trifft: Kugeln, Schrot und Granaten",
      "La fuerza de cada disparo de Regina: balas, cartuchos y granadas",
      "La puissance de chaque tir de Regina : balles, cartouches et grenades",
      "A força de cada tiro de Regina: balas, cartuchos e granadas",
      "レジーナのすべての攻撃の強さ:弾、散弾、グレネード",
      "瑞吉娜每次射击的威力：子弹、霰弹和榴弹",
      "Quanto forte colpisce ogni sparo di Regina: proiettili, cartucce e granate",
      "قوة كل طلقة من ريجينا: الرصاص والخراطيش والقنابل" },
    { "Multiplies Damage Dealt for the handgun",
      "Умножает «Наносимый урон» для пистолета",
      "Multipliziert Verursachter Schaden für die Pistole",
      "Multiplica Daño causado para la pistola",
      "Multiplie Dégâts infligés pour le pistolet",
      "Multiplica Dano causado para a pistola",
      "「与ダメージ」にさらに掛ける倍率(ハンドガン)",
      "手枪在“造成的伤害”基础上的倍率",
      "Moltiplica Danni inflitti per la pistola",
      "يضاعف «الضرر المسبب» للمسدس" },
    { "Multiplies Damage Dealt for the shotgun, except darts",
      "Умножает «Наносимый урон» для дробовика, кроме дротиков",
      "Multipliziert Verursachter Schaden für die Schrotflinte, außer Pfeilen",
      "Multiplica Daño causado para la escopeta, salvo los dardos",
      "Multiplie Dégâts infligés pour le fusil à pompe, sauf les fléchettes",
      "Multiplica Dano causado para a espingarda, exceto os dardos",
      "「与ダメージ」にさらに掛ける倍率(ショットガン、ダートを除く)",
      "霰弹枪（飞镖除外）在“造成的伤害”基础上的倍率",
      "Moltiplica Danni inflitti per il fucile, tranne i dardi",
      "يضاعف «الضرر المسبب» للبندقية، ما عدا السهام" },
    { "Multiplies Damage Dealt for the grenade gun",
      "Умножает «Наносимый урон» для гранатомёта",
      "Multipliziert Verursachter Schaden für den Granatwerfer",
      "Multiplica Daño causado para el lanzagranadas",
      "Multiplie Dégâts infligés pour le lance-grenades",
      "Multiplica Dano causado para o lança-granadas",
      "「与ダメージ」にさらに掛ける倍率(グレネードガン)",
      "榴弹枪在“造成的伤害”基础上的倍率",
      "Moltiplica Danni inflitti per il lanciagranate",
      "يضاعف «الضرر المسبب» لقاذف القنابل" },
    { "Multiplies Damage Dealt for darts",
      "Умножает «Наносимый урон» для дротиков",
      "Multipliziert Verursachter Schaden für Pfeile",
      "Multiplica Daño causado para los dardos",
      "Multiplie Dégâts infligés pour les fléchettes",
      "Multiplica Dano causado para os dardos",
      "「与ダメージ」にさらに掛ける倍率(ダート)",
      "飞镖在“造成的伤害”基础上的倍率",
      "Moltiplica Danni inflitti per i dardi",
      "يضاعف «الضرر المسبب» للسهام" },
    { "Ammo and healing items lying around become other random ones. Key items stay as in the game",
      "Патроны и лечебные предметы, что лежат в комнатах, становятся другими, случайными. Ключевые предметы - как в игре",
      "Herumliegende Munition und Heilgegenstände werden zu anderen, zufälligen. Schlüsselgegenstände bleiben wie im Spiel",
      "La munición y los objetos de curación que hay por ahí pasan a ser otros al azar. Los objetos clave siguen como en el juego",
      "Les munitions et les objets de soin qui traînent deviennent d'autres, au hasard. Les objets clés restent comme dans le jeu",
      "A munição e os itens de cura espalhados viram outros, aleatórios. Os itens-chave continuam como no jogo",
      "落ちている弾薬と回復アイテムが別のランダムなものになります。重要アイテムはゲームどおりです",
      "散落的弹药和治疗物品会变成随机的其他物品。关键物品保持原样",
      "Munizioni e oggetti curativi sparsi diventano altri, a caso. Gli oggetti chiave restano come nel gioco",
      "تصبح الذخيرة وعناصر العلاج الملقاة عناصر أخرى عشوائية. تبقى العناصر الأساسية كما في اللعبة" },
    { "How much health every dinosaur has: how many hits it takes to fall",
      "Сколько здоровья у каждого динозавра: сколько попаданий нужно, чтобы он упал",
      "Wie viel Gesundheit jeder Dinosaurier hat: wie viele Treffer er braucht, bis er fällt",
      "Cuánta salud tiene cada dinosaurio: cuántos impactos hacen falta para que caiga",
      "La santé de chaque dinosaure : combien de coups il faut pour qu'il tombe",
      "Quanta saúde cada dinossauro tem: quantos acertos são precisos para ele cair",
      "恐竜それぞれの体力。倒すのに必要な命中数が変わります",
      "每只恐龙的生命值：需要命中多少次才会倒下",
      "Quanta salute ha ogni dinosauro: quanti colpi servono per abbatterlo",
      "مقدار صحة كل ديناصور: كم إصابة يحتاج حتى يسقط" },
    { "Multiplies Dinosaur Health for raptors",
      "Умножает «Здоровье динозавров» для рапторов",
      "Multipliziert Dinosaurier-Gesundheit für Raptoren",
      "Multiplica Salud de los dinosaurios para los raptores",
      "Multiplie Santé des dinosaures pour les raptors",
      "Multiplica Saúde dos dinossauros para os raptores",
      "「恐竜の体力」にさらに掛ける倍率(ラプトル)",
      "迅猛龙在“恐龙生命值”基础上的倍率",
      "Moltiplica Salute dei dinosauri per i raptor",
      "يضاعف «صحة الديناصورات» للرابتورات" },
    { "Multiplies Dinosaur Health for pteranodons",
      "Умножает «Здоровье динозавров» для птеранодонов",
      "Multipliziert Dinosaurier-Gesundheit für Pteranodons",
      "Multiplica Salud de los dinosaurios para los pteranodontes",
      "Multiplie Santé des dinosaures pour les ptéranodons",
      "Multiplica Saúde dos dinossauros para os pteranodontes",
      "「恐竜の体力」にさらに掛ける倍率(プテラノドン)",
      "无齿翼龙在“恐龙生命值”基础上的倍率",
      "Moltiplica Salute dei dinosauri per gli pteranodonti",
      "يضاعف «صحة الديناصورات» للبتيرانودونات" },
    { "Multiplies Dinosaur Health for the Tyrannosaurus: how many hits it takes to drive it away",
      "Умножает «Здоровье динозавров» для тиранозавра: сколько попаданий нужно, чтобы его прогнать",
      "Multipliziert Dinosaurier-Gesundheit für den Tyrannosaurus: wie viele Treffer es braucht, ihn zu vertreiben",
      "Multiplica Salud de los dinosaurios para el tiranosaurio: cuántos impactos hacen falta para ahuyentarlo",
      "Multiplie Santé des dinosaures pour le tyrannosaure : combien de coups il faut pour le chasser",
      "Multiplica Saúde dos dinossauros para o tiranossauro: quantos acertos são precisos para afugentá-lo",
      "「恐竜の体力」にさらに掛ける倍率(ティラノサウルス)。追い払うのに必要な命中数が変わります",
      "霸王龙在“恐龙生命值”基础上的倍率：需要命中多少次才能把它赶走",
      "Moltiplica Salute dei dinosauri per il tirannosauro: quanti colpi servono per scacciarlo",
      "يضاعف «صحة الديناصورات» للتيرانوصور: كم إصابة تلزم لطرده" },
    { "Multiplies Dinosaur Health for the Therizinosaurus",
      "Умножает «Здоровье динозавров» для теризинозавра",
      "Multipliziert Dinosaurier-Gesundheit für den Therizinosaurus",
      "Multiplica Salud de los dinosaurios para el terizinosaurio",
      "Multiplie Santé des dinosaures pour le thérizinosaure",
      "Multiplica Saúde dos dinossauros para o terizinossauro",
      "「恐竜の体力」にさらに掛ける倍率(テリジノサウルス)",
      "镰刀龙在“恐龙生命值”基础上的倍率",
      "Moltiplica Salute dei dinosauri per il terizinosauro",
      "يضاعف «صحة الديناصورات» للثيريزينوصور" },
    { "Multiplies Dinosaur Health for compsognathus",
      "Умножает «Здоровье динозавров» для компсогнатов",
      "Multipliziert Dinosaurier-Gesundheit für Compsognathus",
      "Multiplica Salud de los dinosaurios para los compsognatos",
      "Multiplie Santé des dinosaures pour les compsognathes",
      "Multiplica Saúde dos dinossauros para os compsognatos",
      "「恐竜の体力」にさらに掛ける倍率(コンプソグナトゥス)",
      "美颌龙在“恐龙生命值”基础上的倍率",
      "Moltiplica Salute dei dinosauri per i compsognati",
      "يضاعف «صحة الديناصورات» للكومبسوجناثوس" },
    { "A bar over every dinosaur shows how much health it has left. After Damage: it appears when the dinosaur is hurt and hides 3 seconds later",
      "Над каждым динозавром - шкала оставшегося у него здоровья. После урона: шкала видна, когда динозавра ранят, и прячется через 3 секунды",
      "Über jedem Dinosaurier zeigt eine Leiste, wie viel Gesundheit er noch hat. Nach Schaden: erscheint, wenn er verletzt wird, und verschwindet nach 3 Sekunden",
      "Una barra sobre cada dinosaurio muestra cuánta salud le queda. Tras el daño: aparece cuando lo hieren y se oculta a los 3 segundos",
      "Une barre au-dessus de chaque dinosaure montre la santé qui lui reste. Après dégâts : apparaît quand il est blessé et disparaît 3 secondes plus tard",
      "Uma barra sobre cada dinossauro mostra quanta saúde ainda lhe resta. Após dano: aparece quando ele é ferido e some 3 segundos depois",
      "各恐竜の上に残り体力をゲージで表示。ダメージ後: 傷を負うと表示され、3秒後に消える",
      "每只恐龙上方的条形显示其剩余生命值。受伤后：恐龙受伤时显示，3秒后隐藏",
      "Una barra sopra ogni dinosauro mostra quanta salute gli resta. Dopo il danno: appare quando viene ferito e sparisce dopo 3 secondi",
      "شريط فوق كل ديناصور يبين ما تبقى له من صحة. بعد الضرر: يظهر عندما يصاب ويختفي بعد 3 ثوان" },
    { "Two or three times as many dinosaurs in every room, of the kinds already there",
      "Вдвое или втрое больше динозавров в каждой комнате, тех же видов, что там есть",
      "Zwei- oder dreimal so viele Dinosaurier in jedem Raum, von den Arten, die dort schon sind",
      "El doble o el triple de dinosaurios en cada sala, de los tipos que ya hay allí",
      "Deux ou trois fois plus de dinosaures dans chaque pièce, des types déjà présents",
      "O dobro ou o triplo de dinossauros em cada sala, dos tipos que já estão lá",
      "各部屋の恐竜が2倍または3倍に。種類はその部屋にいるものと同じです",
      "每个房间的恐龙变为两倍或三倍，种类与房间原有的相同",
      "Il doppio o il triplo dei dinosauri in ogni stanza, dei tipi già presenti",
      "ضعف أو ثلاثة أضعاف عدد الديناصورات في كل غرفة، من الأنواع الموجودة فيها" },
    { "Every dinosaur of a room becomes this kind. Random: each one its own kind, the Tyrannosaurus stays. Takes effect in the next room",
      "Все динозавры комнаты становятся этим видом. Случайно - у каждого свой вид, тиранозавр остаётся. Действует со следующей комнаты",
      "Jeder Dinosaurier eines Raums wird zu dieser Art. Zufällig: jeder seine eigene Art, der Tyrannosaurus bleibt. Wirkt ab dem nächsten Raum",
      "Todos los dinosaurios de una sala pasan a ser de este tipo. Aleatorio: cada uno de su propio tipo, el tiranosaurio se mantiene. Se aplica en la siguiente sala",
      "Tous les dinosaures d'une pièce deviennent de ce type. Aléatoire : chacun son propre type, le tyrannosaure reste. Prend effet dans la pièce suivante",
      "Todos os dinossauros de uma sala passam a ser deste tipo. Aleatório: cada um de um tipo, o tiranossauro continua. Vale a partir da próxima sala",
      "部屋の恐竜がすべてこの種類になります。ランダム:1体ずつ別の種類に(ティラノサウルスはそのまま)。次の部屋から反映されます",
      "房间里的所有恐龙都变为此种类。随机：每只各为一种，霸王龙不变。从下一个房间起生效",
      "Tutti i dinosauri di una stanza diventano di questo tipo. Casuale: ognuno il suo tipo, il tirannosauro resta. Ha effetto dalla stanza successiva",
      "تصبح كل ديناصورات الغرفة من هذا النوع. عشوائي: لكل واحد نوعه، ويبقى التيرانوصور. يسري من الغرفة التالية" },
    /* 02.11.2026: «Всё оружие» - список; раскрытия «по видам» и «по оружию» (CHEATS) */
    { "All",
      "Всё",
      "Alle",
      "Todas",
      "Toutes",
      "Todas",
      "すべて",
      "全部",
      "Tutte",
      "الكل" },
    { "Best Only",
      "Только лучшее",
      "Nur die besten",
      "Solo las mejores",
      "Les meilleures",
      "Só as melhores",
      "最強のみ",
      "仅最强",
      "Solo le migliori",
      "الأفضل فقط" },
    { "Show",
      "Показать",
      "Anzeigen",
      "Mostrar",
      "Afficher",
      "Mostrar",
      "表示",
      "显示",
      "Mostra",
      "إظهار" },
    { "Hide",
      "Скрыть",
      "Ausblenden",
      "Ocultar",
      "Masquer",
      "Ocultar",
      "隠す",
      "隐藏",
      "Nascondi",
      "إخفاء" },
    { "By Dinosaur Kind",
      "По видам динозавров",
      "Nach Dinosaurierart",
      "Por tipo de dinosaurio",
      "Par type de dinosaure",
      "Por tipo de dinossauro",
      "恐竜の種類別",
      "按恐龙种类",
      "Per tipo di dinosauro",
      "حسب نوع الديناصور" },
    { "By Weapon",
      "По оружию",
      "Nach Waffe",
      "Por arma",
      "Par arme",
      "Por arma",
      "武器別",
      "按武器",
      "Per arma",
      "حسب السلاح" },
    { "By Ammo Kind",
      "По видам патронов",
      "Nach Munitionsart",
      "Por tipo de munición",
      "Par type de munitions",
      "Por tipo de munição",
      "弾薬の種類別",
      "按弹药种类",
      "Per tipo di munizioni",
      "حسب نوع الذخيرة" },
    /* 02.11.2026: Unlimited Continues (CHEATS) */
    { "Unlimited Continues",
      "Бесконечные продолжения",
      "Unbegrenzte Fortsetzungen",
      "Continuaciones ilimitadas",
      "Continues illimités",
      "Continues ilimitados",
      "コンティニュー無制限",
      "无限接关",
      "Continue illimitati",
      "استمرارات غير محدودة" },
    { "After a death you can always continue in the same room. Normally the game gives 5, then sends you to the last save",
      "После гибели всегда можно продолжить в той же комнате. Обычно игра даёт 5 продолжений, потом - к последнему сохранению",
      "Nach dem Tod kannst du immer im selben Raum weitermachen. Normalerweise gibt das Spiel 5, dann geht es zum letzten Spielstand",
      "Tras morir siempre puedes continuar en la misma sala. Normalmente el juego da 5 y luego te manda a la última partida guardada",
      "Après une mort, vous pouvez toujours continuer dans la même pièce. D'habitude le jeu en donne 5, puis renvoie à la dernière sauvegarde",
      "Depois de morrer, você sempre pode continuar na mesma sala. Normalmente o jogo dá 5, depois manda para o último save",
      "死亡後はいつでも同じ部屋からコンティニューできます。通常は5回まで、その後は最後のセーブからです",
      "死亡后总能在同一个房间接关。通常游戏只给5次，之后回到上次存档",
      "Dopo la morte puoi sempre continuare nella stessa stanza. Di solito il gioco ne dà 5, poi ti manda all'ultimo salvataggio",
      "بعد الموت يمكنك دائما المتابعة في الغرفة نفسها. عادة تمنح اللعبة 5 مرات، ثم تعيدك إلى آخر حفظ" },
    /* 02.11.2026: Break Free at Once (CHEATS) */
    { "Break Free at Once",
      "Вырываться сразу",
      "Sofort losreißen",
      "Liberarse al instante",
      "Se libérer aussitôt",
      "Libertar-se na hora",
      "即座に振りほどく",
      "立即挣脱",
      "Liberarsi subito",
      "التحرر فورا" },
    { "No button mashing when a dinosaur pins Regina or in DANGER scenes: she breaks free by herself",
      "Не нужно жать кнопки, когда динозавр прижал Регину, и в сценах DANGER: она вырывается сама",
      "Kein Tastenhämmern, wenn ein Dinosaurier Regina festhält, und in DANGER-Szenen: Sie reißt sich von selbst los",
      "Sin machacar botones cuando un dinosaurio inmoviliza a Regina ni en las escenas DANGER: se libera sola",
      "Pas besoin de marteler les boutons quand un dinosaure plaque Regina ni dans les scènes DANGER : elle se libère d'elle-même",
      "Sem apertar botões sem parar quando um dinossauro prende Regina nem nas cenas DANGER: ela se solta sozinha",
      "恐竜に押さえ込まれた時もDANGERシーンでもボタン連打は不要。レジーナが自力で振りほどきます",
      "被恐龙按住时和 DANGER 场景中无需连按按钮，瑞吉娜会自己挣脱",
      "Niente pressione frenetica dei tasti quando un dinosauro blocca Regina o nelle scene DANGER: si libera da sola",
      "لا حاجة للضغط المتكرر على الأزرار عندما يثبّت ديناصور ريجينا أو في مشاهد DANGER: تتحرر بنفسها" },
    { "Separate values that multiply the row above",
      "Отдельные значения, которые умножают строку выше",
      "Einzelne Werte, die die Zeile darüber multiplizieren",
      "Valores separados que multiplican la fila de arriba",
      "Des valeurs séparées qui multiplient la ligne du dessus",
      "Valores separados que multiplicam a linha acima",
      "上の項目に掛ける個別の倍率",
      "单独设置的数值，与上一行相乘",
      "Valori separati che moltiplicano la riga sopra",
      "قيم منفصلة تضاعف السطر الذي فوقها" },
    /* 03.11.2026: CHEATS - Give Item и Give (выдача предмета в сумку), названия предметов, сообщения выдачи */
    { "Give Item",
      "Выдать предмет",
      "Gegenstand geben",
      "Dar objeto",
      "Donner un objet",
      "Dar item",
      "アイテム入手",
      "获得物品",
      "Ottieni oggetto",
      "منح عنصر" },
    { "The item that Give puts in the bag",
      "Предмет, который «Выдать» кладёт в сумку",
      "Der Gegenstand, den „Geben“ in die Tasche legt",
      "El objeto que Dar pone en la bolsa",
      "L'objet que Donner met dans le sac",
      "O item que Dar coloca na bolsa",
      "「入手」でバッグに入れるアイテム",
      "“获得”放进包里的物品",
      "L'oggetto che Ottieni mette nella borsa",
      "العنصر الذي يضعه «منح» في الحقيبة" },
    { "Give",
      "Выдать",
      "Geben",
      "Dar",
      "Donner",
      "Dar",
      "入手",
      "获得",
      "Ottieni",
      "منح" },
    { "A full stack of the chosen item goes in the bag, as much as fits. Only during play",
      "Полная стопка выбранного предмета ложится в сумку, сколько влезет. Только во время игры",
      "Ein voller Stapel des gewählten Gegenstands kommt in die Tasche, so viel hineinpasst. Nur während des Spiels",
      "Un lote completo del objeto elegido va a la bolsa, lo que quepa. Solo durante la partida",
      "Une pile complète de l'objet choisi va dans le sac, autant qu'il en tient. Seulement en jeu",
      "Uma pilha completa do item escolhido vai para a bolsa, o quanto couber. Só durante o jogo",
      "選んだアイテムを1枠分いっぱいまでバッグに入れます。入る分だけ。プレイ中のみ",
      "把一整组所选物品放进包里，能放多少放多少。仅限游戏中",
      "Una pila completa dell'oggetto scelto va nella borsa, quanto ci sta. Solo durante il gioco",
      "تدخل رزمة كاملة من العنصر المختار إلى الحقيبة بقدر ما تتسع. أثناء اللعب فقط" },
    { "9mm Parabellum",
      "9 мм Парабеллум",
      "9mm Parabellum",
      "9 mm Parabellum",
      "9 mm Parabellum",
      "9 mm Parabellum",
      "9mmパラベラム弾",
      "9毫米帕拉贝鲁姆弹",
      "9 mm Parabellum",
      "طلقات 9 ملم بارابيلوم" },
    { "40S&W Bullets",
      "Патроны .40 S&W",
      ".40 S&W-Patronen",
      "Balas .40 S&W",
      "Balles .40 S&W",
      "Balas .40 S&W",
      ".40 S&W弾",
      ".40 S&W子弹",
      "Proiettili .40 S&W",
      "طلقات .40 S&W" },
    { "SG Bullets",
      "Патроны SG",
      "SG-Patronen",
      "Cartuchos SG",
      "Cartouches SG",
      "Cartuchos SG",
      "SG弾",
      "SG霰弹",
      "Cartucce SG",
      "خراطيش SG" },
    { "Slag Bullets",
      "Патроны Slag",
      "Slag-Patronen",
      "Cartuchos Slag",
      "Cartouches Slag",
      "Cartuchos Slag",
      "スラグ弾",
      "Slag霰弹",
      "Cartucce Slag",
      "خراطيش Slag" },
    { "Grenade Bullets",
      "Гранаты",
      "Granaten",
      "Granadas",
      "Grenades",
      "Granadas",
      "グレネード弾",
      "榴弹",
      "Granate",
      "قنابل" },
    { "Heat Bullets",
      "Гранаты Heat",
      "Heat-Granaten",
      "Granadas Heat",
      "Grenades Heat",
      "Granadas Heat",
      "ヒート弾",
      "Heat榴弹",
      "Granate Heat",
      "قنابل Heat" },
    { "Anesthetic Dart S",
      "Снотворный дротик S",
      "Betäubungspfeil S",
      "Dardo anestésico S",
      "Fléchette anesthésiante S",
      "Dardo anestésico S",
      "麻酔ダートS",
      "麻醉镖S",
      "Dardo anestetico S",
      "سهم مخدر S" },
    { "Anesthetic Dart M",
      "Снотворный дротик M",
      "Betäubungspfeil M",
      "Dardo anestésico M",
      "Fléchette anesthésiante M",
      "Dardo anestésico M",
      "麻酔ダートM",
      "麻醉镖M",
      "Dardo anestetico M",
      "سهم مخدر M" },
    { "Anesthetic Dart L",
      "Снотворный дротик L",
      "Betäubungspfeil L",
      "Dardo anestésico L",
      "Fléchette anesthésiante L",
      "Dardo anestésico L",
      "麻酔ダートL",
      "麻醉镖L",
      "Dardo anestetico L",
      "سهم مخدر L" },
    { "Poison Dart",
      "Ядовитый дротик",
      "Giftpfeil",
      "Dardo venenoso",
      "Fléchette empoisonnée",
      "Dardo venenoso",
      "毒ダート",
      "毒镖",
      "Dardo avvelenato",
      "سهم مسموم" },
    { "Hemostat",
      "Гемостатик",
      "Blutstiller",
      "Hemostático",
      "Hémostatique",
      "Hemostático",
      "止血剤",
      "止血剂",
      "Emostatico",
      "موقف النزيف" },
    { "Med. Pak S",
      "Аптечка S",
      "Medipack S",
      "Botiquín S",
      "Trousse de soins S",
      "Kit médico S",
      "救急キットS",
      "急救包S",
      "Kit medico S",
      "حقيبة طبية S" },
    { "Med. Pak M",
      "Аптечка M",
      "Medipack M",
      "Botiquín M",
      "Trousse de soins M",
      "Kit médico M",
      "救急キットM",
      "急救包M",
      "Kit medico M",
      "حقيبة طبية M" },
    { "Med. Pak L",
      "Аптечка L",
      "Medipack L",
      "Botiquín L",
      "Trousse de soins L",
      "Kit médico L",
      "救急キットL",
      "急救包L",
      "Kit medico L",
      "حقيبة طبية L" },
    { "Resuscitation",
      "Реанимация",
      "Wiederbelebung",
      "Reanimación",
      "Réanimation",
      "Ressuscitação",
      "蘇生剤",
      "复苏剂",
      "Rianimazione",
      "الإنعاش" },
    { "Anesthetic Aid",
      "Добавка к снотворному",
      "Betäubungszusatz",
      "Aditivo anestésico",
      "Additif anesthésiant",
      "Aditivo anestésico",
      "麻酔補助剤",
      "麻醉增效剂",
      "Additivo anestetico",
      "مضاف مخدر" },
    { "Recovery Aid",
      "Добавка к лечению",
      "Heilzusatz",
      "Aditivo curativo",
      "Additif de soin",
      "Aditivo de cura",
      "回復補助剤",
      "恢复增效剂",
      "Additivo curativo",
      "مضاف علاجي" },
    { "Intensifier",
      "Усилитель",
      "Verstärker",
      "Intensificador",
      "Intensificateur",
      "Intensificador",
      "強化剤",
      "强化剂",
      "Intensificatore",
      "مقوي" },
    { "Multiplier",
      "Умножитель",
      "Vervielfacher",
      "Multiplicador",
      "Multiplicateur",
      "Multiplicador",
      "増量剤",
      "倍增剂",
      "Moltiplicatore",
      "مضاعف" },
    { "Put in the bag",
      "Положено в сумку",
      "In die Tasche gelegt",
      "Puesto en la bolsa",
      "Mis dans le sac",
      "Colocado na bolsa",
      "バッグに入れました",
      "已放进包里",
      "Messo nella borsa",
      "وضع في الحقيبة" },
    { "No room in the bag",
      "В сумке нет места",
      "Kein Platz in der Tasche",
      "No hay sitio en la bolsa",
      "Plus de place dans le sac",
      "Não há espaço na bolsa",
      "バッグに空きがありません",
      "包里没有空位",
      "Non c'è posto nella borsa",
      "لا مكان في الحقيبة" },
    { "Only during play",
      "Только во время игры",
      "Nur während des Spiels",
      "Solo durante la partida",
      "Seulement en jeu",
      "Só durante o jogo",
      "プレイ中のみ",
      "仅限游戏中",
      "Solo durante il gioco",
      "أثناء اللعب فقط" },
    { "Cheats are off",
      "Читы выключены",
      "Cheats sind aus",
      "Trucos desactivados",
      "Triches désactivées",
      "Trapaças desativadas",
      "チート無効",
      "作弊已关闭",
      "Trucchi disattivati",
      "الغش متوقف" },
    /* 03.11.2026: CHEATS - складные разделы (Expand All / Collapse All, пояснения заголовков) */
    /* ⭐ 16.11.2026: строка Vibration (CONTROLS), пресеты читов (CHEATS) */
    { "Vibration",
      "Вибрация",
      "Vibration",
      "Vibración",
      "Vibrations",
      "Vibração",
      "振動",
      "振动",
      "Vibrazione",
      "الاهتزاز" },
    { "Gamepad vibration, as the original game has it on the console. Off: the gamepad never vibrates",
      "Вибрация геймпада, как у оригинальной игры на консоли. Выкл - геймпад не вибрирует",
      "Gamepad-Vibration wie im Originalspiel auf der Konsole. Aus: Das Gamepad vibriert nie",
      "Vibración del mando, como en el juego original en la consola. No: el mando nunca vibra",
      "Vibrations de la manette, comme dans le jeu d'origine sur console. Non : la manette ne vibre jamais",
      "Vibração do controle, como no jogo original no console. Não: o controle nunca vibra",
      "オリジナル版のゲーム機と同じゲームパッドの振動。オフ:ゲームパッドは振動しません",
      "手柄振动，与主机上的原版游戏相同。关：手柄从不振动",
      "Vibrazione del controller, come nel gioco originale su console. No: il controller non vibra mai",
      "اهتزاز وحدة التحكم كما في اللعبة الأصلية على الجهاز. إيقاف: لا تهتز وحدة التحكم أبدا" },
    { "Preset",
      "Пресет",
      "Profil",
      "Perfil",
      "Profil",
      "Perfil",
      "プリセット",
      "预设",
      "Profilo",
      "الإعداد المسبق" },
    { "The preset for Load Preset and Save Preset. Each of the 10 presets keeps its own values of every cheat",
      "Пресет для «Загрузить пресет» и «Сохранить пресет». Каждый из 10 пресетов хранит свои значения всех читов",
      "Das Profil für „Profil laden“ und „Profil speichern“. Jedes der 10 Profile speichert eigene Werte aller Cheats",
      "El perfil para Cargar perfil y Guardar perfil. Cada uno de los 10 perfiles guarda sus propios valores de todos los trucos",
      "Le profil pour Charger le profil et Enregistrer le profil. Chacun des 10 profils garde ses propres valeurs de toutes les triches",
      "O perfil para Carregar perfil e Salvar perfil. Cada um dos 10 perfis guarda seus próprios valores de todas as trapaças",
      "「プリセットを読み込む」と「プリセットを保存」の対象。10個のプリセットはそれぞれ全チートの値を保持します",
      "“载入预设”和“保存预设”所用的预设。10个预设各自保存所有作弊项的数值",
      "Il profilo per Carica profilo e Salva profilo. Ognuno dei 10 profili conserva i propri valori di tutti i trucchi",
      "الإعداد المسبق لـ «تحميل الإعداد المسبق» و«حفظ الإعداد المسبق». يحفظ كل من الإعدادات العشرة قيمه الخاصة لكل خيارات الغش" },
    { "Load Preset",
      "Загрузить пресет",
      "Profil laden",
      "Cargar perfil",
      "Charger le profil",
      "Carregar perfil",
      "プリセットを読み込む",
      "载入预设",
      "Carica profilo",
      "تحميل الإعداد المسبق" },
    { "Every cheat takes the value kept in the chosen preset",
      "Все читы получают значения, сохранённые в выбранном пресете",
      "Alle Cheats übernehmen die Werte aus dem gewählten Profil",
      "Todos los trucos toman los valores guardados en el perfil elegido",
      "Toutes les triches prennent les valeurs gardées dans le profil choisi",
      "Todas as trapaças recebem os valores guardados no perfil escolhido",
      "すべてのチートが選んだプリセットに保存された値になります",
      "所有作弊项都改为所选预设中保存的数值",
      "Tutti i trucchi prendono i valori conservati nel profilo scelto",
      "تأخذ كل خيارات الغش القيم المحفوظة في الإعداد المسبق المختار" },
    { "Save Preset",
      "Сохранить пресет",
      "Profil speichern",
      "Guardar perfil",
      "Enregistrer le profil",
      "Salvar perfil",
      "プリセットを保存",
      "保存预设",
      "Salva profilo",
      "حفظ الإعداد المسبق" },
    { "The current values of every cheat go into the chosen preset, in place of the ones it kept",
      "Текущие значения всех читов записываются в выбранный пресет вместо прежних",
      "Die aktuellen Werte aller Cheats kommen in das gewählte Profil und ersetzen die bisherigen",
      "Los valores actuales de todos los trucos se guardan en el perfil elegido en lugar de los anteriores",
      "Les valeurs actuelles de toutes les triches vont dans le profil choisi, à la place des anciennes",
      "Os valores atuais de todas as trapaças vão para o perfil escolhido, no lugar dos anteriores",
      "現在の全チートの値を選んだプリセットに保存し、以前の値と置き換えます",
      "将所有作弊项的当前数值存入所选预设，替换原有数值",
      "I valori attuali di tutti i trucchi vanno nel profilo scelto, al posto di quelli precedenti",
      "تحفظ القيم الحالية لكل خيارات الغش في الإعداد المسبق المختار بدلا من السابقة" },
    { "Preset loaded",
      "Пресет загружен",
      "Profil geladen",
      "Perfil cargado",
      "Profil chargé",
      "Perfil carregado",
      "プリセットを読み込みました",
      "已载入预设",
      "Profilo caricato",
      "تم تحميل الإعداد المسبق" },
    { "Preset saved",
      "Пресет сохранён",
      "Profil gespeichert",
      "Perfil guardado",
      "Profil enregistré",
      "Perfil salvo",
      "プリセットを保存しました",
      "已保存预设",
      "Profilo salvato",
      "تم حفظ الإعداد المسبق" },
    { "This preset is empty",
      "Этот пресет пуст",
      "Dieses Profil ist leer",
      "Este perfil está vacío",
      "Ce profil est vide",
      "Este perfil está vazio",
      "このプリセットは空です",
      "此预设为空",
      "Questo profilo è vuoto",
      "هذا الإعداد المسبق فارغ" },
    { "Could not save the preset",
      "Не удалось сохранить пресет",
      "Profil konnte nicht gespeichert werden",
      "No se pudo guardar el perfil",
      "Impossible d'enregistrer le profil",
      "Não foi possível salvar o perfil",
      "プリセットを保存できませんでした",
      "无法保存预设",
      "Impossibile salvare il profilo",
      "تعذر حفظ الإعداد المسبق" },
    { "Could not load the preset",
      "Не удалось загрузить пресет",
      "Profil konnte nicht geladen werden",
      "No se pudo cargar el perfil",
      "Impossible de charger le profil",
      "Não foi possível carregar o perfil",
      "プリセットを読み込めませんでした",
      "无法载入预设",
      "Impossibile caricare il profilo",
      "تعذر تحميل الإعداد المسبق" },
    { "Expand All",
      "Раскрыть все",
      "Alle aufklappen",
      "Desplegar todo",
      "Tout déplier",
      "Expandir tudo",
      "すべて開く",
      "全部展开",
      "Espandi tutto",
      "توسيع الكل" },
    { "Collapse All",
      "Свернуть все",
      "Alle zuklappen",
      "Plegar todo",
      "Tout replier",
      "Recolher tudo",
      "すべて閉じる",
      "全部收起",
      "Comprimi tutto",
      "طي الكل" },
    { "Opens or closes every section of this tab",
      "Раскрывает или сворачивает все разделы вкладки",
      "Klappt alle Abschnitte dieses Reiters auf oder zu",
      "Despliega o pliega todas las secciones de esta pestaña",
      "Déplie ou replie toutes les sections de cet onglet",
      "Expande ou recolhe todas as seções desta aba",
      "このタブのすべてのセクションを開くか閉じます",
      "展开或收起此页的所有分组",
      "Espande o comprime tutte le sezioni di questa scheda",
      "يفتح أو يطوي كل أقسام هذا التبويب" },
    { "Opens or closes this section",
      "Раскрывает или сворачивает раздел",
      "Klappt diesen Abschnitt auf oder zu",
      "Despliega o pliega esta sección",
      "Déplie ou replie cette section",
      "Expande ou recolhe esta seção",
      "このセクションを開くか閉じます",
      "展开或收起此分组",
      "Espande o comprime questa sezione",
      "يفتح هذا القسم أو يطويه" },
};

/* Перевод строки меню. На английском (язык 0) возвращает её же — поиск не
 * нужен, поэтому по умолчанию это стоит ровно ничего. */
const char *dc_tr(const char *en) {
    const int L = g_dc_menu_lang;
    if (L <= 0 || L >= DC_LANG_COUNT || !en) return en;
    for (size_t i = 0; i < sizeof s_tr8 / sizeof s_tr8[0]; i++)
        if (strcmp(s_tr8[i][0], en) == 0) return s_tr8[i][L] ? s_tr8[i][L] : en;
    if (L == 1)                          /* скрытые страницы — только русский */
        for (size_t i = 0; i < sizeof s_tr / sizeof s_tr[0]; i++)
            if (strcmp(s_tr[i][0], en) == 0) return s_tr[i][1];
    return en;   /* нет перевода — показываем как есть, а не пустоту */
}
/* 09.12.2026: a string of the table in the language given - the words of the new-game screen go in the language of the
 * game's own strips, not of the menu (gpu.c ng_build) */
const char *dc_tr_lang(const char *en, int lang) {
    if (lang <= 0 || lang >= DC_LANG_COUNT || !en) return en;
    for (size_t i = 0; i < sizeof s_tr8 / sizeof s_tr8[0]; i++)
        if (strcmp(s_tr8[i][0], en) == 0) return s_tr8[i][lang] ? s_tr8[i][lang] : en;
    return en;
}

static int s_open;
static int s_page;      /* активная вкладка */
static int s_sel;       /* выбранная строка внутри вкладки */
static int s_scroll;    /* прокрутка списка */

/* Геометрия последнего нарисованного кадра — по ней работает мышь.
 * Заполняется в dc_menu_draw, читается в dc_menu_mouse. */
typedef struct { int x, y, w, h, idx; } DcHit;
static DcHit s_row_hit[64];   int s_row_hits;
static DcHit s_tab_hit[12];   int s_tab_hits;
static int   s_val_x, s_val_x2;   /* зона значения: левая стрелка и правая */
/* 01.12.2026 (player: "the scrollbar does not work; and there may be a gamepad"): the text menu (now the page GRAPHICS >
 * Experimental) as the styled one has it since 20.10 - a thick scrollbar taken by the mouse and dragged while the left button
 * is held, a click on the bar puts the thumb under the mouse; the list follows the selected row only when the selection
 * changed (keys, gamepad, wheel, hover), else a drag would be undone the next frame. main.cpp asks dc_menu_mouse every frame
 * with the cursor where it is: a cursor resting on a row took the selection back from the keys, the gamepad and the wheel
 * each frame - the list did not move. Hover now needs the mouse to move, as in the styled menu (dc_menu_ui_mouse). */
static int   s_sb_on, s_sb_x0, s_sb_x1, s_sb_y0, s_sb_h, s_sb_ty, s_sb_th, s_sb_n, s_sb_fit;   /* the scrollbar drawn */
static int   s_sb_drag, s_sb_grab;
static int   s_sel_seen = -2, s_page_seen = -1;   /* the selection the list last followed */
static int   s_mx, s_my, s_mprimed;               /* where the mouse was: hover only when it moves */
static void sb_to(int my) {
    const int span = s_sb_h - s_sb_th;
    float f = span > 0 ? (float)(my - s_sb_grab - s_sb_y0) / (float)span : 0.0f;
    f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
    s_scroll = (int)lroundf(f * (float)(s_sb_n - s_sb_fit));
}

/* Сообщение внизу («Настройки сохранены», «Применится после перезапуска»). */
static char  s_note[128];
static int   s_note_frames;
/* ⭐ 01.11.2026 (сверка Controls): срок сообщения - 3 с по часам, а не 180 кадров: у игрока сотни кадров в секунду, и
 * «Assigned», «This key cannot be assigned» пропадали за доли секунды. Ожидание клавиши висит, пока ждём, как было.
 * DC_MENU_NOTE_MS=0 - как было (180 кадров). */
static Uint32 s_note_until;
static int note_ms_on(void) {
    static int en = -1;
    if (en < 0) { const char *e = getenv("DC_MENU_NOTE_MS"); en = (e && *e == '0') ? 0 : 1; }
    return en;
}

/* ---- вспомогательное ------------------------------------------------------ */

/* Убрать последний знак строки целиком, не разрывая UTF-8. */
static void utf8_pop(char *s) {
    size_t n = strlen(s);
    while (n > 0) { n--; if (((unsigned char)s[n] & 0xC0) != 0x80) break; }
    s[n] = 0;
}

/* 01.11.2026: строки, которые показываются не всегда (вкладка CHEATS - только то, что игра умеет); фильтр задаёт main.cpp */
static int (*s_row_vis)(int opt);
void dc_menu_set_row_filter(int (*visible)(int opt)) { s_row_vis = visible; }
/* 13.12.2026: our rows stand among main.cpp's (dc_menu_init, s_all) - main.cpp's filters take the number of a row in ITS
 * table, so the menu's number goes through s_all_orig (-1: a row of ours, always shown, never folded) */
static DcOpt *s_all;                                 /* main.cpp's rows and ours (dc_menu_init) */
static int   *s_all_orig;
static int menu_to_main(int i) { return (s_all_orig && s_opts == s_all) ? s_all_orig[i] : i; }
static int row_vis(int i) {
    if (!s_row_vis) return 1;
    const int o = menu_to_main(i);
    return o < 0 ? 1 : s_row_vis(o);
}

/* ⭐ 03.11.2026 (игрок: «во вкладке Cheats есть типа оглавление разделов... сделай еще, чтобы их можно было складывать... ты
 * вот заходишь во вкладку Cheats, и там все закрытые разделы. И ты выбираешь открыть нужный раздел, типа враги. Кликаешь по
 * нему, открываешь... Потом можешь его закрыть, выбрать другой, либо открыть все»): складные разделы. На странице, которую
 * main.cpp назвал складной (dc_menu_set_fold), заголовок выбирается; OK, щелчок и стрелки вправо / влево раскрывают и
 * сворачивают его раздел - строки до следующего заголовка. Строки до первого заголовка и отмеченные main.cpp (Restore
 * Defaults) видны всегда. Открыли меню или перешли на вкладку - все разделы свёрнуты. Строка, чей set - s_fold_all
 * («Expand All»), раскрывает все, а когда все раскрыты, называется «Collapse All» и сворачивает. DC_MENU_FOLD=0 - как было. */
static int  (*s_fold_page)(int page);
static int  (*s_fold_free)(int opt);
static int fold_free(int i) { if (!s_fold_free) return 0; const int o = menu_to_main(i); return o < 0 ? 0 : s_fold_free(o); }
static void (*s_fold_all)(float v);
static unsigned char s_fold_open[1024];               /* раскрыт ли раздел: по номеру строки его заголовка */
static int  s_fold_focus = -1;                        /* раздел, раскрытый щелчком или OK: dc_splash.cpp поднимает его наверх */
int dc_menu_fold_on(void) {
    static int en = -1;
    if (en < 0) { const char *e = getenv("DC_MENU_FOLD"); en = (e && *e == '0') ? 0 : 1; }
    return en;
}
void dc_menu_set_fold(int (*page_folds)(int page), int (*row_free)(int opt), void (*all_set)(float v)) {
    s_fold_page = page_folds; s_fold_free = row_free; s_fold_all = all_set;
}
/* 04.11.2026 (игрок: «во вкладке читов я сказал выдать себе патроны, но что-то не выдалось ничего»): в журнале игрока ни одной
 * строки Give - OK пришёлся на Give Item, а OK на перечислении листает значение (9mm -> 40S&W). Строка, чей set - s_eok_set:
 * OK и щелчок по названию зовут s_eok_act (выдать), стрелки и щелчок по значению листают. DC_MENU_ENUM_OK=0 - как было */
static void (*s_eok_set)(float v);
static void (*s_eok_act)(float v);
void dc_menu_set_enum_ok(void (*row_set)(float v), void (*act)(float v)) { s_eok_set = row_set; s_eok_act = act; }
static int enum_ok_row(int i) {
    static int en = -1;
    if (en < 0) { const char *e = getenv("DC_MENU_ENUM_OK"); en = (e && *e == '0') ? 0 : 1; }
    return en && s_eok_act && i >= 0 && i < s_count && s_opts[i].type == DC_OPT_ENUM && s_opts[i].set && s_opts[i].set == s_eok_set;
}
static int fold_page(int page) { return s_fold_page && dc_menu_fold_on() && s_fold_page(page); }
static int fold_is_head(int i) {
    return i >= 0 && i < s_count && i < (int)sizeof s_fold_open && s_opts[i].type == DC_OPT_HEADER && fold_page(s_opts[i].page);
}
static int fold_open(int i) { return i >= 0 && i < (int)sizeof s_fold_open && s_fold_open[i]; }
/* заголовок раздела строки i; -1 - строка вне разделов (или её заголовок не виден - тогда сворачивать нечем) */
static int fold_head(int i) {
    if (i < 0 || i >= s_count || s_opts[i].type == DC_OPT_HEADER || !fold_page(s_opts[i].page) || fold_free(i))
        return -1;
    for (int j = i - 1; j >= 0; j--)
        if (s_opts[j].page == s_opts[i].page && s_opts[j].type == DC_OPT_HEADER)
            return (fold_is_head(j) && row_vis(j)) ? j : -1;
    return -1;
}
static int fold_hidden(int i) { const int h = fold_head(i); return h >= 0 && !fold_open(h); }
static void fold_set(int h, int open, int focus) {
    if (!fold_is_head(h)) return;
    s_fold_open[h] = (unsigned char)(open ? 1 : 0);
    if (open && focus) s_fold_focus = h;
}
static void fold_enter(void) { memset(s_fold_open, 0, sizeof s_fold_open); s_fold_focus = -1; }
static int fold_all_open(int page) {
    for (int j = 0; j < s_count; j++)
        if (s_opts[j].page == page && fold_is_head(j) && row_vis(j) && !fold_open(j)) return 0;
    return 1;
}
void dc_menu_fold_all(void) {
    const int open = !fold_all_open(s_page);
    for (int j = 0; j < s_count; j++) if (s_opts[j].page == s_page && fold_is_head(j)) fold_set(j, open, 0);
}
int dc_menu_fold_focus(void) { const int f = s_fold_focus; s_fold_focus = -1; return f; }
static int opt_on_page(int i) { return s_opts[i].page == s_page && row_vis(i) && !fold_hidden(i); }
static int opt_selectable(int i) { return s_opts[i].type != DC_OPT_HEADER || fold_is_head(i); }

/* ---- подстраницы и назначения кнопок (04.10 вечер, 6) ------------------------------------------ */
static const char **s_sub_titles;
static int          s_sub_first = -1, s_sub_count;
static int          s_sub_parent = -1, s_sub_parent_sel = -1;   /* откуда открыли подстраницу */
static int          s_cap_opt = -1, s_cap_add;                   /* строка назначения ждёт новую клавишу/кнопку */
static int        (*s_cfg_rd)(const char *, const char *);
static void       (*s_cfg_wr)(FILE *);
static int is_sub(int page) {
    return s_sub_count > 0 && page >= s_sub_first && page < s_sub_first + s_sub_count;
}
void dc_menu_set_subpages(const char **titles, int first_page, int count) {
    s_sub_titles = titles; s_sub_first = first_page; s_sub_count = count;
}
void dc_menu_set_cfg_ext(int (*rd)(const char *, const char *), void (*wr)(FILE *)) { s_cfg_rd = rd; s_cfg_wr = wr; }
static int        (*s_dev_count)(void);
static const char *(*s_dev_label)(int);
void dc_menu_set_dev_hooks(int (*count)(void), const char *(*label)(int)) { s_dev_count = count; s_dev_label = label; }
int  dc_menu_page_parent(void) { return is_sub(s_page) ? s_sub_parent : s_page; }
const char *dc_menu_sub_title(void) {
    return is_sub(s_page) ? s_sub_titles[s_page - s_sub_first] : NULL;
}
int  dc_menu_capturing(void) { return (s_open && s_cap_opt >= 0) ? 1 + (int)(s_opts[s_cap_opt].hi + 0.5f) : 0; }
int  dc_menu_capture_add(void) { return s_cap_add; }
static void sub_leave(void) {
    if (s_cap_opt >= 0) { s_cap_opt = -1; s_note_frames = 0; }   /* ждали клавишу — сообщение «нажмите…» убрать */
    if (!is_sub(s_page)) return;
    s_page = (s_sub_parent >= 0) ? s_sub_parent : 0;
    s_sel = s_sub_parent_sel;
    s_scroll = 0;
}

static int page_first(void) {
    for (int i = 0; i < s_count; i++)
        if (opt_on_page(i) && opt_selectable(i)) return i;
    return -1;
}

static int step_sel(int dir) {
    int i = s_sel + dir;
    while (i >= 0 && i < s_count) {
        if (opt_on_page(i) && opt_selectable(i)) return i;
        i += dir;
    }
    return s_sel;
}

/* Помним и английский ключ сообщения: меню в стиле экранов запуска
 * (dc_splash.cpp) ищет по нему картинку строки в атласе. */
static const char *s_note_key;
static void note_en(const char *en) {
    s_note_key = en;
    snprintf(s_note, sizeof s_note, "%s", dc_tr(en));
    s_note_frames = 180;
    s_note_until = SDL_GetTicks() + 3000u;
}
/* показывать ли сообщение в этом кадре (01.11: по часам, note_ms_on) */
static int note_live(void) {
    if (s_note_frames <= 0) return 0;
    if (s_cap_opt >= 0 || !note_ms_on()) { s_note_frames--; return 1; }
    if ((Sint32)(SDL_GetTicks() - s_note_until) < 0) return 1;
    s_note_frames = 0;
    return 0;
}
void dc_menu_note(const char *text_en) { note_en(text_en); }

/* Число опции: процентами, если у строки задан pct (15.09.2026, игрок: «не понятны
 * некоторые» — «1.00», «18.00», «1700» ничего не говорили), иначе целым или с
 * двумя знаками. Знак «%» есть в цифрах атласа меню. */
/* 02.11.2026 ночь (игрок: «можно было бы сделать в x каком-то, то есть x2, x3, x4»; «в этом нуле... показывается, что это
 * бессмертное»): pct < 0 - множителем «x» (значение × -pct, без лишних нулей); подписи краёв числовой строки - choices: [0] у
 * нижнего предела, [1] у верхнего ("" - нет). DC_CHEAT_ZERO=0 - как было: процентами, без подписей */
static int edge_on(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("DC_CHEAT_ZERO"); v = (e && *e == '0') ? 0 : 1; }
    return v;
}
static const char *edge_label(const DcOpt *o, float v) {
    if (!edge_on() || !o->choices || (o->type != DC_OPT_INT && o->type != DC_OPT_FLOAT)) return NULL;
    const float h = o->step > 0.0f ? o->step * 0.5f : 0.001f;
    if (o->choices[0] && o->choices[0][0] && v <= o->lo + h) return o->choices[0];
    if (o->choices[0] && o->choices[1] && o->choices[1][0] && v >= o->hi - h) return o->choices[1];
    return NULL;
}
static void num_text(const DcOpt *o, float v, char *out, size_t n) {
    if (o->pct < 0.0f && edge_on()) {
        char b[32];
        snprintf(b, sizeof b, "%.2f", v * -o->pct);
        char *e = b + strlen(b) - 1;
        while (e > b && *e == '0') *e-- = 0;
        if (e > b && *e == '.') *e = 0;
        snprintf(out, n, "x%s", b);
        return;
    }
    const float pct = o->pct < 0.0f ? -o->pct * 100.0f : o->pct;   /* откат множителя - снова проценты */
    if (pct > 0.0f) {
        const float p = v * pct;
        const int r = (int)(p + (p < 0 ? -0.5f : 0.5f));
        /* 02.11.2026: шаг строки меньше процента (Regeneration, 0.5 %) - не целое с одним знаком */
        if (o->step * pct < 0.999f && fabsf(p - (float)r) > 0.01f) snprintf(out, n, "%.1f%%", p);
        else snprintf(out, n, "%d%%", r);
    } else if (o->type == DC_OPT_INT) {
        snprintf(out, n, "%d", (int)(v + (v < 0 ? -0.5f : 0.5f)));
    } else {
        snprintf(out, n, "%.2f", v);
    }
}

/* Текст значения опции: "Вкл", "1440x1080", "1.25" и т.п. */
static void value_text(const DcOpt *o, char *out, size_t n) {
    float v = o->get ? o->get() : 0.0f;
    switch (o->type) {
    case DC_OPT_BOOL:
        snprintf(out, n, "%s", dc_tr(v >= 0.5f ? "On" : "Off"));
        break;
    case DC_OPT_ENUM: {
        int idx = (int)(v + 0.5f), max = 0;
        while (o->choices && o->choices[max]) max++;
        if (idx < 0) idx = 0;
        if (max && idx >= max) idx = max - 1;
        snprintf(out, n, "%s", (o->choices && max) ? dc_tr(o->choices[idx]) : "-");
        break; }
    case DC_OPT_INT:
    case DC_OPT_FLOAT: {
        const char *el = edge_label(o, v);
        if (el) snprintf(out, n, "%s", dc_tr(el));
        else num_text(o, v, out, n);
        break; }
    case DC_OPT_ACTION:
        snprintf(out, n, "%s", ">");
        break;
    case DC_OPT_BIND: {                               /* 04.10 (6): входы через « / » */
        int c[DCB_MAX];
        const int k = dcb_get(BIND_MODE(o), BIND_DEV(o), (int)(o->lo + 0.5f), c);
        out[0] = 0;
        for (int i = 0; i < k; i++) {
            const char *l = dcb_code_label(c[i]);
            size_t u = strlen(out);
            snprintf(out + u, n - u, "%s%s", i ? " / " : "", l ? dc_tr(l) : "?");
        }
        int nall = k;
        {   /* 01.11: и неизменные (Esc...), кроме назначенных */
            int f[2];
            const int nf = dcb_fixed(BIND_DEV(o), (int)(o->lo + 0.5f), f);
            for (int j = 0; j < nf; j++) {
                int dup = 0;
                for (int i = 0; i < k; i++) if (c[i] == f[j]) dup = 1;
                if (dup) continue;
                const char *l = dcb_code_label(f[j]);
                size_t u = strlen(out);
                snprintf(out + u, n - u, "%s%s", nall ? " / " : "", l ? dc_tr(l) : "?");
                nall++;
            }
        }
        if (!nall) snprintf(out, n, "%s", "-");
        break; }
    case DC_OPT_DEVICE: {                             /* 04.10 (6): «2. PS5 Controller» / «Auto» */
        const int slot = (int)(v + 0.5f);
        const char *l = s_dev_label ? s_dev_label(slot) : "Auto";
        if (slot > 0) snprintf(out, n, "%d. %s", slot, dc_tr(l));
        else snprintf(out, n, "%s", dc_tr(l));
        break; }
    default:
        out[0] = 0;
    }
}

/* 13.10.2026: пояснение строки - у ENUM со списком hints своё у каждого значения (режимы ходьбы в прицеле) */
static const char *opt_hint(const DcOpt *o) {
    if (o->type == DC_OPT_ENUM && o->hints && o->get) {
        int cnt = 0;
        while (o->hints[cnt]) cnt++;
        const int idx = (int)(o->get() + 0.5f);
        if (idx >= 0 && idx < cnt) return o->hints[idx];
    }
    return o->hint;
}

/* ⭐ 01.11.2026 (сверка Controls, игрок: «Tank ... делаем»): подпись действия. У танкового движения типа игры A / D и стрелки
 * поворачивают Регину - строки Move Left / Move Right называются Turn Left / Turn Right (подстраницы назначений - тип из
 * «For Game Type», список своей раскладки dc_splash.cpp - текущий тип). main.cpp dc_bind_turn_titles, DC_TANK_TITLES=0 - как было. */
const char *dc_bind_title(int mode, int act) {
    if ((act == DCB_LEFT || act == DCB_RIGHT) && dc_bind_turn_titles(mode == DCB_ORIG))
        return act == DCB_LEFT ? DC_ROW_TITLE("Turn Left") : DC_ROW_TITLE("Turn Right");
    return dcb_act_title(act);
}
static const char *opt_title(const DcOpt *o) {
    const int act = (int)(o->lo + 0.5f);
    if (o->type == DC_OPT_BIND && (act == DCB_LEFT || act == DCB_RIGHT)) return dc_bind_title(BIND_MODE(o), act);
    /* 03.11: «Expand All», когда все разделы раскрыты, сворачивает их */
    if (o->type == DC_OPT_ACTION && s_fold_all && o->set == s_fold_all && fold_page(o->page) && fold_all_open(o->page))
        return DC_ROW_TITLE("Collapse All");
    return o->title;
}

static void opt_adjust(const DcOpt *o, int dir) {
    if (!o->get || !o->set) return;
    float v = o->get();
    switch (o->type) {
    case DC_OPT_BOOL:
        v = (v >= 0.5f) ? 0.0f : 1.0f;
        break;
    case DC_OPT_ENUM: {
        int max = 0;
        while (o->choices && o->choices[max]) max++;
        int idx = (int)(v + 0.5f) + dir;
        if (max) { if (idx < 0) idx = max - 1; if (idx >= max) idx = 0; }
        v = (float)idx;
        break; }
    case DC_OPT_INT:
    case DC_OPT_FLOAT:
        v += o->step * (float)dir;
        if (v < o->lo) v = o->lo;
        if (v > o->hi) v = o->hi;
        break;
    case DC_OPT_DEVICE: {                             /* 04.10 (6): Auto и подключённые устройства по кругу */
        const int cnt = s_dev_count ? s_dev_count() : 0;
        int idx = (int)(v + 0.5f) + dir;
        if (idx < 0) idx = cnt; if (idx > cnt) idx = 0;
        v = (float)idx;
        break; }
    default:
        return;
    }
    o->set(v);
    if (o->apply == DC_APPLY_RESTART)      note_en("Applies after a restart");
    else if (o->apply == DC_APPLY_CONFIRM) note_en("Press ENTER to apply");
}

/* ---- файл настроек -------------------------------------------------------- */

static const char *cfg_path(void) { return "dc_user.cfg"; }

/* 30.11.2026: SETTINGS WITHOUT A MENU ROW, kept in dc_user.cfg all the same. The menu's table lives in main.cpp (a file of
 * the framework); these belong to the mod's renderer (gpu_vk_raster.cpp asks for them by name, dc_cfg_extra). dc_menu_load
 * reads them and menu_write writes them back - a line the table does not know would be lost at the next save. */
/* 01.12.2026: and now they have menu rows too (s_mine_* below, on the tabs since 13.12.2026); d - the value a new install
 * has (the tab's Restore Defaults takes dc_user_default.cfg first, dc_menu_reset_page). 13.12.2026: gfx.texfilter is gone -
 * it is the key of main.cpp's own row GRAPHICS > Texture Filtering (v1.08), which the renderer follows */
static struct { const char *id; float v, lo, hi, d; } s_extra[] = {
    { "gfx.texsharp",  0.35f, 0.f, 1.f, 0.35f },   /* how crisp the smooth texels are: 0 - soft (bilinear) ... 1 - crisp */
    { "gfx.sharpen",   0.35f, 0.f, 1.f, 0.35f },   /* sharpening of the 3D picture (contrast adaptive): 0 - off ... 1 */
    { "gfx.screenfilter", 1.0f, 0.f, 1.f, 1.0f },  /* 2D screens, pictures, videos: 1 - smooth, 0 - pixel by pixel */
    { "gfx.screensharp",  0.5f, 0.f, 1.f, 0.5f },  /* how crisp the smooth 2D is: 0 - soft ... 1 - crisp */
    { "gfx.texfar",    1.0f,  0.f, 1.f, 1.0f },    /* 01.12.2026: far textures - taps along the footprint (DC_TEX_FAR wins) */
    { "gfx.dither",    1.0f,  0.f, 1.f, 1.0f },    /* dither against bands in the dark (DC_DITHER wins) */
    { "gfx.lightsoft", 1.0f,  0.f, 1.f, 1.0f },    /* added light rolls off softly (DC_LIGHT_SOFT wins) */
    { "gfx.aolit",     1.0f,  0.f, 1.f, 1.0f },    /* SSAO only on the room's own light (DC_AO_LIT wins) */
    { "gfx.aniso",     16.0f, 1.f, 16.f, 16.0f },  /* anisotropic filtering of the pictures from mods, 1 - off (DC_TEX_ANISO
                                                    * wins); the sampler is made once - after a restart */
    { "mods.texdump",  0.0f,  0.f, 1.f, 0.0f },    /* the game writes its textures to texdump\ (DC_TEX_DUMP wins) */
    { "gfx.relief",    0.5f,  0.f, 1.f, 0.5f },    /* 02.12.2026: relief from the texels' brightness, 0 - flat (DC_RELIEF wins) */
    { "mods.maps",     1.0f,  0.f, 1.f, 1.0f },    /* the normal (_n.png) and glow (_e.png) maps of packs (DC_MODS_MAPS wins) */
    { "gfx.bloom",     0.3f,  0.f, 1.f, 0.3f },    /* 02.12.2026: the halo around bright lights, 0 - off (DC_BLOOM wins) */
    { "gfx.grade",     0.0f,  0.f, 4.f, 0.0f },    /* the colour preset: 0 as is, 1 cinematic, 2 cold horror, 3 warm film,
                                                    * 4 bleach bypass (DC_GRADE wins) */
    { "gfx.grain",     0.0f,  0.f, 1.f, 0.0f },    /* film grain over the 3D picture, 0 - off (DC_GRAIN wins) */
    { "gfx.vignette",  0.0f,  0.f, 1.f, 0.0f },    /* darker corners of the picture, 0 - off (DC_VIGNETTE wins) */
    { "gfx.lens",      0.0f,  0.f, 1.f, 0.0f },    /* 11.12.2026: the 3D picture bent as by a camera lens, 0 - off (DC_LENS wins) */
    { "gfx.lens_ca",   0.0f,  0.f, 1.f, 0.0f },    /* its colours part towards the edges (chromatic aberration), 0 - off (DC_LENS_CA) */
    { "gfx.vhs",       0.0f,  0.f, 1.f, 0.0f },    /* 06.12.2026: the VHS filter over the whole picture, 0 - off (DC_VHS wins) */
    { "gfx.vhs_chaos", 0.5f,  0.f, 1.f, 0.5f },    /* 03.12.2026: how often and how wildly the tape plays up, 0 - never (DC_VHS_CHAOS) */
    { "gfx.vhs_tape",  1.0f,  0.f, 3.f, 1.0f },    /* the tape: 0 fresh, 1 a rental copy, 2 worn, 3 a copy of a copy (DC_VHS_TAPE) */
    { "gfx.hurt",      1.0f,  0.f, 1.f, 1.0f },    /* 05.12.2026: the wounds on the screen at low health, 0 - off (DC_HURT wins) */
    { "gfx.hurt_style", 1.0f, 0.f, 1.f, 1.0f },    /* 0 classic (the darkness, the red pulse), 1 as the remakes (DC_HURT_STYLE) */
    { "gfx.hurt_pad",  1.0f,  0.f, 1.f, 1.0f },    /* in danger the pad beats with her heart (DC_HURT_PAD wins) */
    { "hurt.from",     0.6f, 0.2f, 1.f, 0.6f },    /* her share of HP where the edges begin to darken (no menu row) */
    { "hurt.red",      0.45f, 0.15f, 1.f, 0.45f }, /* and where the red begins */
    { "gfx.dynres",    0.0f,  0.f, 1.f, 0.0f },    /* 22.12.2026: fewer lines while the graphics card is late: 0 - off, 1 - on (DC_DYNRES wins) */
    { "gfx.upscale",   1.0f,  0.f, 1.f, 1.0f },    /* 09.12.2026: the picture onto a bigger screen: 0 - bilinear, 1 - AMD FSR 1.0 (DC_FSR wins) */
    { "gfx.fsr_sharp", 0.8f,  0.f, 1.f, 0.8f },    /* FSR's own sharpening (RCAS) in place of gfx.sharpen, 0 - none (DC_FSR_SHARP wins) */
    { "gfx.texedge",   1.0f,  0.f, 1.f, 1.0f },    /* 03.12.2026: close up the blend follows the picture's diagonals (DC_TEX_EDGE) */
    { "gfx.detail",    0.5f,  0.f, 1.f, 0.5f },    /* a fine grain of the material close to the camera, 0 - off (DC_DETAIL wins) */
    { "gfx.contact",   0.6f,  0.f, 1.f, 0.6f },    /* 03.12.2026: a soft shadow under the characters' feet (DC_CONTACT wins) */
    { "gfx.rim",       0.4f,  0.f, 1.f, 0.4f },    /* a thin light along the characters' edges (DC_RIM wins) */
    { "gfx.depthfog",  0.4f,  0.f, 1.f, 0.4f },    /* far surfaces fade into the room's light (DC_DEPTHFOG wins) */
    { "gfx.mist",      0.5f,  0.f, 1.f, 0.5f },    /* 09.12.2026: a mist low over the floor in the room's light, 0 - off (DC_MIST wins) */
    { "gfx.smoke",     0.7f,  0.f, 1.f, 0.7f },    /* puffs of smoke after shots, a cloud after a grenade, 0 - off (DC_SMOKE wins) */
    /* 20.12.2026 (player: "try to implement the flashlight"): gpu_vk_raster.cpp "THE FLASHLIGHT" */
    { "gfx.flashlight", 0.0f, 0.f, 1.f, 0.0f },    /* Regina's flashlight, its strength, 0 - off (DC_FLASHLIGHT wins) */
    { "gfx.flashbeam", 0.5f,  0.f, 1.f, 0.5f },    /* how much of its beam the air shows, 0 - none (DC_FLASHLIGHT_BEAM wins) */
    /* 09.12.2026: COMBAT (player: "do the combat and shooting first") - GRAPHICS > Experimental > Combat */
    { "gfx.bloodmist", 0.7f,  0.f, 1.f, 0.7f },    /* a dark red mist where her round goes into a creature, 0 - off (DC_BLOODMIST wins) */
    { "hud.ammo",      1.0f,  0.f, 1.f, 1.0f },    /* while she aims, the rounds in her gun by the crosshair (DC_HUD_AMMO wins) */
    { "hud.health",    1.0f,  0.f, 1.f, 1.0f },    /* after a blow or healing, the ring of her health for a moment (DC_HUD_HEALTH) */
    { "game.crit",     0.0f,  0.f, 1.f, 0.0f },    /* now and then a round of her handgun strikes crit.mult times as hard (DC_CRIT) */
    { "crit.chance",   0.10f, 0.f, 1.f, 0.10f },   /* its chance a shot (no menu row) */
    { "crit.mult",     3.0f,  1.f, 10.f, 3.0f },   /* how many times as hard (no menu row) */
    /* 11.12.2026 (player: "add even more from the remakes") - GRAPHICS > Experimental > Combat */
    { "cam.shake",     1.0f,  0.f, 2.f, 1.0f },    /* the camera shakes on a blow, trembles with the game's motors, 0 - off (DC_CAM_SHAKE) */
    { "game.noise",    0.0f,  0.f, 1.f, 0.0f },    /* her shots draw one more raptor into the rooms with raptors (DC_NOISE wins) */
    { "noise.max",     0.5f,  0.f, 1.f, 0.5f },    /* the most the noise gives a visit (no menu row) */
    /* 11.12.2026 (player: "let's do the casings") - GRAPHICS > Experimental > Combat */
    { "gfx.casings",   0.0f,  0.f, 1.f, 0.0f },    /* the spent cases fly out and lie on the floor, 1 - till she leaves the room (11.12.2026;
                                                   * was 0..2, half a minute at 1), less - a minute at full, 0 - off (DC_CASINGS);
                                                   * off by default: the game's own cases fly too (pt_renderer.c, the probe) */
    { "casings.pump",  0.35f, 0.f, 1.f, 0.35f },   /* the shotgun's shell comes out with the pump, seconds after the shot (no menu row) */
    /* 03.12.2026: HARD MODE - its hard.* keys are gone 13.12.2026: Hard sets the CHEATS tab now (dc_cheats.c dc_cheats_hard) */
    /* 13.12.2026: the rand.* keys of the fork's randomizer are gone - the new-game screen sets v1.08's Random Items cheat */
};
static int extra_set(const char *id, float v) {
    for (size_t i = 0; i < sizeof s_extra / sizeof s_extra[0]; i++) {
        if (strcmp(id, s_extra[i].id) != 0) continue;
        s_extra[i].v = v < s_extra[i].lo ? s_extra[i].lo : v > s_extra[i].hi ? s_extra[i].hi : v;
        return 1;
    }
    return 0;
}
float dc_cfg_extra(const char *id, float def) {
    for (size_t i = 0; i < sizeof s_extra / sizeof s_extra[0]; i++)
        if (strcmp(id, s_extra[i].id) == 0) return s_extra[i].v;
    return def;
}
int dc_cfg_extra_set(const char *id, float v) { return extra_set(id, v); }   /* 09.12.2026: main.cpp, the new-game screen */

/* 01.12.2026 (player: "can you add all your settings to the menu? Let it be text and not so pretty"): THE SUBPAGE
 * GRAPHICS > Experimental. The table of the menu lives in main.cpp (a file of the framework); dc_menu_init puts these rows
 * after it in a table of its own (s_all): the row "Experimental" (its string is in the menu atlas, so the GRAPHICS tab keeps
 * its look) before the tab's Restore Defaults, and the subpage's rows on a page of their own. The subpage's strings are not
 * in the atlas: dc_splash.cpp draws it with the text menu (dc_menu_draw), as the player allowed. The rows have no id - the
 * values live in s_extra (dc_user.cfg, dc_cfg_extra), the renderer reads them every frame; anisotropic filtering - after a
 * restart. The environment's DC_* switches still win over them (tests). */
#define MINE_ROW(fn, key) \
    static const char fn##_key[] = key; \
    static float fn##_get(void) { return dc_cfg_extra(key, 0.0f); } \
    static void fn##_set(float v) { extra_set(key, v); }
MINE_ROW(mine_texsharp, "gfx.texsharp")
MINE_ROW(mine_texfar, "gfx.texfar")
MINE_ROW(mine_scrfilter, "gfx.screenfilter")
MINE_ROW(mine_scrsharp, "gfx.screensharp")
MINE_ROW(mine_sharpen, "gfx.sharpen")
MINE_ROW(mine_dither, "gfx.dither")
MINE_ROW(mine_lightsoft, "gfx.lightsoft")
MINE_ROW(mine_aolit, "gfx.aolit")
MINE_ROW(mine_texdump, "mods.texdump")
MINE_ROW(mine_relief, "gfx.relief")
MINE_ROW(mine_maps, "mods.maps")
MINE_ROW(mine_bloom, "gfx.bloom")
MINE_ROW(mine_grade, "gfx.grade")
MINE_ROW(mine_grain, "gfx.grain")
MINE_ROW(mine_vignette, "gfx.vignette")
MINE_ROW(mine_lens, "gfx.lens")                      /* 11.12.2026: the lens */
MINE_ROW(mine_lensca, "gfx.lens_ca")
MINE_ROW(mine_vhs, "gfx.vhs")
MINE_ROW(mine_vhschaos, "gfx.vhs_chaos")
MINE_ROW(mine_vhstape, "gfx.vhs_tape")
static const char *s_ch_vhstape[] = { "Fresh Tape", "Rental Copy", "Worn Tape", "Copy of a Copy", NULL };
MINE_ROW(mine_hurt, "gfx.hurt")                      /* 05.12.2026: the wounds on the screen */
MINE_ROW(mine_hurtstyle, "gfx.hurt_style")
MINE_ROW(mine_hurtpad, "gfx.hurt_pad")
/* 09.12.2026 (player: "still no vibration on the Steam Deck"): turning Heartbeat Vibration on gives one short buzz of the
 * pad (main.cpp dc_pad_test_buzz) - a test that its motors answer at all, also with the game paused */
extern void dc_pad_test_buzz(void);
static void mine_hurtpad_buzz_set(float v) { mine_hurtpad_set(v); if (v >= 0.5f) dc_pad_test_buzz(); }
static const char *s_ch_hurtstyle[] = { "Classic", "Remake", NULL };
MINE_ROW(mine_dynres, "gfx.dynres")                  /* 22.12.2026: the dynamic resolution */
MINE_ROW(mine_upscale, "gfx.upscale")                /* 09.12.2026: FSR 1.0 */
MINE_ROW(mine_fsrsharp, "gfx.fsr_sharp")
static const char *s_ch_upscale[] = { "Bilinear", "FSR 1.0", NULL };
MINE_ROW(mine_texedge, "gfx.texedge")
MINE_ROW(mine_detail, "gfx.detail")
MINE_ROW(mine_contact, "gfx.contact")
MINE_ROW(mine_rim, "gfx.rim")
MINE_ROW(mine_depthfog, "gfx.depthfog")
MINE_ROW(mine_mist, "gfx.mist")                      /* 09.12.2026: the room mist and the gun smoke */
MINE_ROW(mine_smoke, "gfx.smoke")
MINE_ROW(mine_flashlight, "gfx.flashlight")           /* 20.12.2026: the flashlight */
MINE_ROW(mine_flashbeam, "gfx.flashbeam")
MINE_ROW(mine_bloodmist, "gfx.bloodmist")            /* 09.12.2026: combat */
MINE_ROW(mine_hudammo, "hud.ammo")
MINE_ROW(mine_hudhealth, "hud.health")
MINE_ROW(mine_crit, "game.crit")
MINE_ROW(mine_shake, "cam.shake")                    /* 11.12.2026: the live camera, the noise of her shots */
MINE_ROW(mine_noise, "game.noise")
MINE_ROW(mine_casings, "gfx.casings")                /* 11.12.2026: the shell casings */
static const char *s_ch_grade[] = { "As Is", "Cinematic", "Cold Horror", "Warm Film", "Bleach Bypass", NULL };
static const char *s_ch_aniso[] = { "Off", "2x", "4x", "8x", "16x", NULL };
static float mine_aniso_get(void) {                  /* the value 1, 2, 4, 8, 16 in the file - the choice 0..4 here */
    const float a = dc_cfg_extra("gfx.aniso", 16.0f);
    return a >= 12.0f ? 4.0f : a >= 6.0f ? 3.0f : a >= 3.0f ? 2.0f : a >= 1.5f ? 1.0f : 0.0f;
}
static void mine_aniso_set(float v) {
    const int i = (int)(v + 0.5f);
    extra_set("gfx.aniso", (float)(1 << (i < 0 ? 0 : i > 4 ? 4 : i)));
}
static void mine_fast(float v);
/* 13.12.2026 (player: "In the new version a window in the corner shows how the game looks while you change the graphics, as
 * in the remake... I want my graphics settings on that same tab"): NO SUBPAGE ANY MORE - the rows stand on the tabs among
 * main.cpp's own, before the tab's Restore Defaults (dc_menu_init): the picture on GRAPHICS after v1.08's Experimental rows,
 * where the window with the game shows each change; what is not a picture - on GAME (combat) and CAMERA (Camera Shake).
 * The tab's Restore Defaults now covers them too (dc_menu_reset_page, by s_mine_key). "Smooth Textures" is gone - v1.08's
 * Texture Filtering is the same setting.
 * 14.12.2026 (player: "the whole interface in the style of the original repository"): no section headers of our own - the
 * author's tabs are plain lists, so the picture rows simply continue his Experimental section; their strings are baked into
 * the author's menu atlas (mod/tools/menu_atlas_ext.py, the same fonts and sizes), so they are drawn as his own rows */
static const DcOpt s_mine_gfx[] = {
    { NULL, "Texture Crispness", "How crisp the smooth textures are: 0% soft, 100% crisp",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.35f, NULL, mine_texsharp_get, mine_texsharp_set, 100.0f, NULL },
    { NULL, "Steady Distant Textures",
      "Several samples along slanted floors and far walls, so they do not shimmer when the camera moves",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_texfar_get, mine_texfar_set, 0, NULL },
    { NULL, "Smooth Outlines",
      "Close up, slanted lines, letters and outlines of the game's textures and screens become slopes instead of steps",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_texedge_get, mine_texedge_set, 0, NULL },
    { NULL, "Surface Relief",
      "Bumps, seams and bricks drawn from each texture catch the light of lamps, flashes and the moon. 0%: flat, as before",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.5f, NULL, mine_relief_get, mine_relief_set, 100.0f, NULL },
    { NULL, "Close-Up Detail", "A fine grain of the material on surfaces close to the camera hides their blur. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.5f, NULL, mine_detail_get, mine_detail_set, 100.0f, NULL },
    { NULL, "Smooth Screens and Videos",
      "The title, menus, pictures and videos are filtered smoothly. Off: pixel by pixel, as before",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_scrfilter_get, mine_scrfilter_set, 0, NULL },
    { NULL, "Screen Crispness", "How crisp the smooth screens and videos are: 0% soft, 100% crisp",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.5f, NULL, mine_scrsharp_get, mine_scrsharp_set, 100.0f, NULL },
    /* 22.12.2026: gpu_vk_raster.cpp dcvk_dyn_frame */
    { NULL, "Dynamic Resolution",
      "Draws the 3D picture with fewer lines while the video card cannot keep up with the Frame Rate, and at full Render Resolution when it can",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 0, NULL, mine_dynres_get, mine_dynres_set, 0, NULL },
    /* 09.12.2026 (player: a monitor now - "do 1"): gpu_vk_raster.cpp fsr_*, main.cpp dc_raster_copy */
    { NULL, "Upscaling Filter",
      "How the picture is enlarged to the screen: a smooth stretch, or AMD FSR 1.0 - crisp edges and fine detail. Only when the screen is bigger than the picture",
      0, DC_OPT_ENUM, DC_APPLY_LIVE, 0, 1, 1, 1, s_ch_upscale, mine_upscale_get, mine_upscale_set, 0, NULL },
    { NULL, "FSR Sharpness", "How sharp FSR makes the enlarged picture; with FSR it takes the place of Sharpening. 0%: none",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.8f, NULL, mine_fsrsharp_get, mine_fsrsharp_set, 100.0f, NULL },
    { NULL, "Sharpening", "Contrast adaptive sharpening of the 3D picture; the interface and text stay as they are",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.35f, NULL, mine_sharpen_get, mine_sharpen_set, 100.0f, NULL },
    { NULL, "Dithering", "Removes banding in dark gradients of light and shadow",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_dither_get, mine_dither_set, 0, NULL },
    { NULL, "Soft Highlights", "Flashes, the moon and glowing panels roll off softly instead of burning a surface white",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_lightsoft_get, mine_lightsoft_set, 0, NULL },
    { NULL, "Shade Room Light Only",
      "Ambient occlusion darkens only the room's own light: muzzle flashes and glowing panels stay bright",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_aolit_get, mine_aolit_set, 0, NULL },
    { NULL, "Halo Around Bright Lights",
      "A soft halo around lamps, screens, fire and flashes, from the brightest points of the picture. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.3f, NULL, mine_bloom_get, mine_bloom_set, 100.0f, NULL },
    { NULL, "Colour Preset",
      "The colour of the 3D picture: as the game has it, or the look of a film. The interface and text stay as they are",
      0, DC_OPT_ENUM, DC_APPLY_LIVE, 0, 4, 1, 0, s_ch_grade, mine_grade_get, mine_grade_set, 0, NULL },
    { NULL, "Film Grain", "A light grain of film over the 3D picture. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.0f, NULL, mine_grain_get, mine_grain_set, 100.0f, NULL },
    { NULL, "Vignette", "The corners of the picture grow darker, as through a camera lens. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.0f, NULL, mine_vignette_get, mine_vignette_set, 100.0f, NULL },
    /* 11.12.2026 (player: "add even more from the remakes"): gpu_vk_raster.cpp lens_run, dc_lens.frag */
    { NULL, "Lens Distortion", "The 3D picture bends a little, as through a camera lens; the interface and text stay straight. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.0f, NULL, mine_lens_get, mine_lens_set, 100.0f, NULL },
    { NULL, "Chromatic Aberration",
      "Towards the edges of the 3D picture its colours part a little, as in a real lens: red outwards, blue inwards. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.0f, NULL, mine_lensca_get, mine_lensca_set, 100.0f, NULL },
    { NULL, "VHS Filter", "The look of a videotape on an old TV: colour that bleeds, tape noise, a wavering picture. The whole picture. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.0f, NULL, mine_vhs_get, mine_vhs_set, 100.0f, NULL },
    { NULL, "VHS Chaos", "How often and how wildly the tape plays up: tracking bands, jumps, rolls, snow, creases, a clogged head. 0%: calm",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.5f, NULL, mine_vhschaos_get, mine_vhschaos_set, 100.0f, NULL },
    { NULL, "VHS Tape", "The tape the picture plays from: a fresh one, a rental copy, a worn one, or a copy made from a copy",
      0, DC_OPT_ENUM, DC_APPLY_LIVE, 0, 3, 1, 1, s_ch_vhstape, mine_vhstape_get, mine_vhstape_set, 0, NULL },
    /* 05.12.2026 (player: "at low health - darker edges and a red mask that pulses at the edges"): gpu_vk_raster.cpp hurt_* */
    { NULL, "Low Health Effect", "As Regina weakens the edges darken and a red mask beats with her heart; a blow flashes red. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 1.0f, NULL, mine_hurt_get, mine_hurt_set, 100.0f, NULL },
    { NULL, "Low Health Style",
      "Classic: darker edges and a red pulse. Remake: also veins, colour draining away and the edges smearing on each beat",
      0, DC_OPT_ENUM, DC_APPLY_LIVE, 0, 1, 1, 1, s_ch_hurtstyle, mine_hurtstyle_get, mine_hurtstyle_set, 0, NULL },
    { NULL, "Contact Shadows", "A soft shadow under the feet of Regina and the creatures, also without the lamps' shadows. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.6f, NULL, mine_contact_get, mine_contact_set, 100.0f, NULL },
    { NULL, "Rim Light", "A thin light along the edges of Regina and the creatures, so they do not sink into dark rooms. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.4f, NULL, mine_rim_get, mine_rim_set, 100.0f, NULL },
    { NULL, "Depth Haze", "Far surfaces fade a little into the room's own light, as air does - the room gets depth. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.4f, NULL, mine_depthfog_get, mine_depthfog_set, 100.0f, NULL },
    /* 09.12.2026 (player: "1, 2 and 3"): gpu_vk_raster.cpp "THE ROOM MIST AND THE GUN SMOKE" */
    { NULL, "Room Mist",
      "A mist drifts low over the floor in the room's own light: barely there indoors, a night ground mist under the open sky. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.5f, NULL, mine_mist_get, mine_mist_set, 100.0f, NULL },
    { NULL, "Gun Smoke",
      "Each shot leaves a puff of smoke at the muzzle, the shotgun a thicker one; a grenade leaves a cloud that settles and melts away. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.7f, NULL, mine_smoke_get, mine_smoke_set, 100.0f, NULL },
    /* 20.12.2026 (player: "try to implement the flashlight"): gpu_vk_raster.cpp "THE FLASHLIGHT", pt_renderer.c fll_frame */
    { NULL, "Flashlight",
      "Regina carries a flashlight: it lights where the camera looks, and from the gun to the crosshair while she aims. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.0f, NULL, mine_flashlight_get, mine_flashlight_set, 100.0f, NULL },
    { NULL, "Flashlight Beam",
      "How much of the flashlight's beam the air shows: the dust in it and the room mist light up. 0%: none",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.5f, NULL, mine_flashbeam_get, mine_flashbeam_set, 100.0f, NULL },
    /* 09.12.2026 (player: "do the combat and shooting first"): main.cpp dc_hud_frame (the counter, the ring), pt_renderer.c
     * dc_crit_mult (the critical shot), gpu_vk_raster.cpp dcvk_blood_add (the blood mist) */
    { NULL, "Blood Mist",
      "In Modern, where a round goes into a creature a dark red mist bursts out, hangs and settles; thicker from the shotgun and grenades. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.7f, NULL, mine_bloodmist_get, mine_bloodmist_set, 100.0f, NULL },
    /* 11.12.2026 (player: "let's do the casings"): gpu_vk_raster.cpp "THE SHELL CASINGS" (dcvk_casing_add, dc_casing.vert/.frag) */
    { NULL, "Shell Casings",
      "Spent cases fly out of the handgun and the shotgun to Regina's right, bounce on the floor and lie there: at 100% till she leaves the room, below that they fade sooner (half a minute at 50%). 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 1, 0.05f, 0.0f, NULL, mine_casings_get, mine_casings_set, 100.0f, NULL },
    { NULL, "Anisotropic Filtering", "Sharpness of HD textures from mods on slanted floors and walls. Applies after a restart",
      0, DC_OPT_ENUM, DC_APPLY_RESTART, 0, 4, 1, 4, s_ch_aniso, mine_aniso_get, mine_aniso_set, 0, NULL },
    { NULL, "Maps from Packs",
      "A picture's normal map (name_n.png) shapes its relief, its glow map (name_e.png) shines by itself",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_maps_get, mine_maps_set, 0, NULL },
    { NULL, "Export Game Textures",
      "Each texture the game draws goes to the texdump folder next to the game, with its line of index.txt",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 0, NULL, mine_texdump_get, mine_texdump_set, 0, NULL },
    /* 04.12.2026: one press - the lighter settings for the Steam Deck (mine_fast) */
    { NULL, "Faster on Steam Deck",
      "For more frames: 720p, FXAA, Low ambient occlusion; Shadows, Lamp Haze, Materials, outlines, relief and detail off",
      0, DC_OPT_ACTION, DC_APPLY_LIVE, 0, 0, 0, 0, NULL, NULL, mine_fast, 0, NULL },
};
static const DcOpt s_mine_game[] = {
    { NULL, "Ammo Counter",
      "While Regina aims, the rounds in her gun show beside the crosshair, with the shotgun's load; amber when few, red when empty",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_hudammo_get, mine_hudammo_set, 0, NULL },
    { NULL, "Health Ring",
      "After a blow or healing, a ring of Regina's health shows for a moment in the bottom right corner",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_hudhealth_get, mine_hudhealth_set, 0, NULL },
    { NULL, "Critical Shots",
      "Now and then a handgun round strikes three times as hard (in Modern, only with the crosshair settled): a gold flash and a short buzz",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 0, NULL, mine_crit_get, mine_crit_set, 0, NULL },
    { NULL, "Noise Draws Raptors",
      "Raptors hear Regina's shots: the more she fires, the likelier one more comes into a room with raptors. The noise fades in a minute or two",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 0, NULL, mine_noise_get, mine_noise_set, 0, NULL },
    { NULL, "Heartbeat Vibration", "In danger the pad beats with Regina's heart, as strongly as its vibration is set",
      0, DC_OPT_BOOL, DC_APPLY_LIVE, 0, 1, 1, 1, NULL, mine_hurtpad_get, mine_hurtpad_buzz_set, 0, NULL },
};
static const DcOpt s_mine_cam[] = {
    /* 11.12.2026 (player: "add even more from the remakes"): main.cpp dc_shake_frame (the live camera), memory.c
     * dc_noise_shot (the noise of her shots: one more raptor by extra_raptor_tick) */
    { NULL, "Camera Shake",
      "In Modern the camera shakes when Regina takes a blow and trembles while the game shakes the pad. 0%: off",
      0, DC_OPT_FLOAT, DC_APPLY_LIVE, 0, 2, 0.05f, 1.0f, NULL, mine_shake_get, mine_shake_set, 100.0f, NULL },
};
#define MINE_ROWS(t) ((int)(sizeof t / sizeof t[0]))
static const struct { const char *page; const DcOpt *rows; int n; } s_mine_at[] = {
    { "GAME", s_mine_game, MINE_ROWS(s_mine_game) },
    { "CAMERA", s_mine_cam, MINE_ROWS(s_mine_cam) },
    { "GRAPHICS", s_mine_gfx, MINE_ROWS(s_mine_gfx) },
};
#define MINE_AT_N ((int)(sizeof s_mine_at / sizeof s_mine_at[0]))
/* the dc_user.cfg key of each of our rows (by its get): the tab's Restore Defaults */
#define MK(fn) { fn##_get, fn##_key }
static const struct { float (*get)(void); const char *key; } s_mine_key[] = {
    MK(mine_texsharp), MK(mine_texfar), MK(mine_scrfilter), MK(mine_scrsharp), MK(mine_sharpen), MK(mine_dither),
    MK(mine_lightsoft), MK(mine_aolit), MK(mine_texdump), MK(mine_relief), MK(mine_maps), MK(mine_bloom), MK(mine_grade),
    MK(mine_grain), MK(mine_vignette), MK(mine_lens), MK(mine_lensca), MK(mine_vhs), MK(mine_vhschaos), MK(mine_vhstape),
    MK(mine_hurt), MK(mine_hurtstyle), MK(mine_hurtpad), MK(mine_dynres), MK(mine_upscale), MK(mine_fsrsharp), MK(mine_texedge),
    MK(mine_detail), MK(mine_contact), MK(mine_rim), MK(mine_depthfog), MK(mine_mist), MK(mine_smoke), MK(mine_flashlight), MK(mine_flashbeam), MK(mine_bloodmist),
    MK(mine_hudammo), MK(mine_hudhealth), MK(mine_crit), MK(mine_shake), MK(mine_noise), MK(mine_casings),
    { mine_aniso_get, "gfx.aniso" },
};
#undef MK
static const char *mine_key_of(const DcOpt *o) {
    for (size_t k = 0; o->get && k < sizeof s_mine_key / sizeof s_mine_key[0]; k++)
        if (s_mine_key[k].get == o->get) return s_mine_key[k].key;
    return NULL;
}
static const char **s_all_key;                       /* per row of s_all: our dc_user.cfg key, NULL - main.cpp's row */

/* 18.10.2026 (разбор кода): файл пишется рядом (dc_user.cfg.tmp) и встаёт на место одной операцией (savestate.c) -
 * прежде "w" поверх старого стирал все настройки ещё до записи, и сбой или выход в этот миг оставлял пустой файл. */
extern int dc_file_finish(FILE *f);
extern int dc_replace_file(const char *tmp, const char *dst);
static int menu_write(void) {
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "%s.tmp", cfg_path());
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    fprintf(f, "version=1\n");
    for (int i = 0; i < s_count; i++) {
        const DcOpt *o = &s_opts[i];
        if (!o->id || o->type == DC_OPT_HEADER || o->type == DC_OPT_ACTION || o->type == DC_OPT_BIND || !o->get) continue;
        fprintf(f, "%s=%.4f\n", o->id, o->get());
    }
    for (size_t i = 0; i < sizeof s_extra / sizeof s_extra[0]; i++)   /* 30.11.2026: без строки в меню */
        fprintf(f, "%s=%.4f\n", s_extra[i].id, s_extra[i].v);
    if (s_cfg_wr) s_cfg_wr(f);                        /* 04.10 (6): своя раскладка кнопок */
    if (!dc_file_finish(f) || !dc_replace_file(tmp, cfg_path())) { remove(tmp); return 0; }
    return 1;
}

/* 02.11.2026: настройки экрана и графики одной строкой «id=значение» - отчёт записи скорости у игроков (dc_perfrec.cpp,
 * DinoCrisisME_perf.txt). Зовёт главный поток: геттеры меню смотрят окно и устройство */
int dc_settings_dump(char *out, int cap) {
    int n = 0;
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    for (int i = 0; i < s_count; i++) {
        const DcOpt *o = &s_opts[i];
        if (!o->id || o->type == DC_OPT_HEADER || o->type == DC_OPT_ACTION || o->type == DC_OPT_BIND || !o->get) continue;
        if (strncmp(o->id, "scr.", 4) && strncmp(o->id, "gfx.", 4) && strncmp(o->id, "game.", 5)) continue;
        const int k = snprintf(out + n, (size_t)(cap - n), "%s%s=%g", n ? " " : "", o->id, (double)o->get());
        if (k < 0 || k >= cap - n) { out[n] = 0; break; }
        n += k;
    }
    return n;
}

void dc_menu_save(void) {
    if (!menu_write()) { note_en("Could not write dc_user.cfg"); return; }
    note_en("Settings saved");
}

/* То же без строки «Настройки сохранены»: её показывает только меню, и при
 * сохранении с экрана выбора языка она всплыла бы при следующем открытии. */
void dc_menu_save_quiet(void) {
    if (!menu_write()) fprintf(stderr, "dc_settings: failed to write dc_user.cfg\n");
}

int g_dc_menu_loading = 0;
void dc_menu_load(void) {
    FILE *f = fopen(cfg_path(), "r");
    if (!f) return;
    char line[256];
    int applied = 0;
    g_dc_menu_loading = 1;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        float v = (float)atof(eq + 1);
        int found = 0;
        for (int i = 0; i < s_count; i++) {
            const DcOpt *o = &s_opts[i];
            if (!o->id || !o->set) continue;
            if (strcmp(line, o->id) != 0) continue;
            /* Значения из файла — источник истины: они выигрывают у env,
             * иначе повторится грабля dc_debug.cfg («настройки из bat не
             * работают»). */
            o->set(v);
            applied++;
            found = 1;
            break;
        }
        if (!found && extra_set(line, v)) { applied++; found = 1; }   /* 30.11.2026: без строки в меню */
        if (!found && s_cfg_rd) {                     /* 04.10 (6): строки своей раскладки кнопок */
            char *val = eq + 1;
            size_t n = strlen(val);
            while (n && (val[n - 1] == '\n' || val[n - 1] == '\r' || val[n - 1] == ' ')) val[--n] = 0;
            if (s_cfg_rd(line, val)) applied++;
        }
    }
    g_dc_menu_loading = 0;
    fclose(f);
    if (applied)
        fprintf(stderr, "dc_settings: dc_user.cfg - %d values applied\n", applied);
}

/* ---- состояние ------------------------------------------------------------ */

void dc_menu_init(const DcOpt *opts, int count, const char **pages, int page_count) {
    s_pages = pages; s_page_count = page_count;
    /* 13.12.2026: main.cpp's table and our rows in one (s_all): each block of s_mine_at on its tab before the tab's Restore
     * Defaults (the last row of a tab: dc_splash.cpp gives it a gap), else after the tab's last row; a tab not there - the
     * block is left out. s_all_orig - the row's number in main.cpp's table (-1: ours), s_all_key - our row's key */
    int ins[MINE_AT_N], pg[MINE_AT_N], total = count;
    for (int b = 0; b < MINE_AT_N; b++) {
        ins[b] = -1; pg[b] = -1;
        for (int p = 0; p < page_count; p++) if (pages && pages[p] && strcmp(pages[p], s_mine_at[b].page) == 0) pg[b] = p;
        if (pg[b] < 0 || !opts) continue;
        int last = -1, rd = -1;
        for (int i = 0; i < count; i++) {
            if (opts[i].page != pg[b]) continue;
            last = i;
            if (opts[i].type == DC_OPT_ACTION && opts[i].title && strcmp(opts[i].title, "Restore Defaults") == 0) rd = i;
        }
        if (last < 0) continue;
        ins[b] = (rd >= 0 && rd == last) ? rd : last + 1;
        total += s_mine_at[b].n;
    }
    DcOpt *all = (opts && count >= 0 && total > count) ? (DcOpt *)realloc(s_all, sizeof(DcOpt) * (size_t)total) : NULL;
    if (all) s_all = all;
    int *orig = all ? (int *)realloc(s_all_orig, sizeof(int) * (size_t)total) : NULL;
    if (orig) s_all_orig = orig;
    const char **keys = orig ? (const char **)realloc((void *)s_all_key, sizeof(char *) * (size_t)total) : NULL;
    if (keys) s_all_key = keys;
    if (!all || !orig || !keys) {                     /* none of our tabs (or no memory): the table as it is */
        s_opts = opts; s_count = count;
    } else {
        int n = 0;
        for (int i = 0; i <= count; i++) {
            for (int b = 0; b < MINE_AT_N; b++) {
                if (ins[b] != i) continue;
                for (int k = 0; k < s_mine_at[b].n; k++) {
                    all[n] = s_mine_at[b].rows[k]; all[n].page = pg[b];
                    orig[n] = -1; keys[n] = mine_key_of(&all[n]); n++;
                }
            }
            if (i < count) { all[n] = opts[i]; orig[n] = i; keys[n] = NULL; n++; }
        }
        s_opts = all; s_count = n;
    }
    s_page = 0;
    s_sel = page_first();
}
/* 02.11.2026: последних вкладок нет после запуска (читы на чужом образе: CHEATS - последняя) */
void dc_menu_set_page_count(int n) {
    if (n < 1 || n >= s_page_count) return;
    s_page_count = n;
    if (s_page >= n) { s_page = 0; s_sel = page_first(); }
}

int dc_menu_is_open(void) { return s_open; }

void dc_menu_close(void) {
    if (!s_open) return;
    s_open = 0;
    sub_leave();                                      /* 04.10 (6): открыть снова — на вкладке, а не в подстранице */
    dc_menu_save();
    { extern void dc_cheats_menu_closed(void); dc_cheats_menu_closed(); }   /* 15.11.2026 (P3): файл читов - заново после меню */
}

void dc_menu_toggle(void) {
    if (s_open) { dc_menu_close(); return; }
    s_open = 1;
    fold_enter();                                     /* 03.11: разделы свёрнуты; выбор из свёрнутого - на его заголовок */
    if (s_sel >= 0 && s_sel < s_count && fold_hidden(s_sel)) s_sel = fold_head(s_sel);
    if (s_sel < 0 || s_sel >= s_count || !opt_on_page(s_sel)) s_sel = page_first();
    s_scroll = 0;
    s_mprimed = 0; s_sb_drag = 0; s_sel_seen = -2;   /* 01.12.2026: where the mouse stands at opening is not a move */
}

void dc_menu_open_sub(int page) {
    if (!s_open || !is_sub(page) || page == s_page) return;
    if (!is_sub(s_page)) { s_sub_parent = s_page; s_sub_parent_sel = s_sel; }
    s_page = page;
    s_sel = page_first();
    s_scroll = 0;
    s_cap_opt = -1;
}

/* ⭐ 01.11.2026 (сверка Controls, пункт 7: «несовпадение с текстом - правь текст»): движение мышь не берёт (main.cpp bc_kb,
 * маска 0) - в пояснении строк движения и в сообщении ожидания только клавиша, а кнопка мыши и колесо на эти строки не
 * назначаются («This key cannot be assigned»). DC_BIND_MOVE_NOMOUSE=0 - как было. */
static int bind_move_nomouse_on(void) {
    static int en = -1;
    if (en < 0) { const char *e = getenv("DC_BIND_MOVE_NOMOUSE"); en = (e && *e == '0') ? 0 : 1; }
    return en;
}
static int bind_kb_move(const DcOpt *o) {           /* строка клавиатуры Move Forward .. Move Right */
    const int act = (int)(o->lo + 0.5f);
    return BIND_DEV(o) == DCB_KB && act >= DCB_FWD && act <= DCB_RIGHT;
}

/* строка назначения: начать ожидание входа (add — добавить к прежним) */
static void bind_start(int opt, int add) {
    if (opt < 0 || opt >= s_count || s_opts[opt].type != DC_OPT_BIND) return;
    s_cap_opt = opt; s_cap_add = add;
    /* строки сообщений — каждая своим вызовом: menu_strings.py берёт их отсюда в атлас */
    if (BIND_DEV(&s_opts[opt]) == DCB_PAD) note_en("Press a gamepad button - wait 5 s to cancel");
    else if (bind_move_nomouse_on() && bind_kb_move(&s_opts[opt])) note_en("Press a key - Esc to cancel");
    else note_en("Press a key or a mouse button - Esc to cancel");
    s_note_frames = 100000;                           /* висит, пока ждём */
}

void dc_menu_capture_input(int code) {
    if (s_cap_opt < 0) return;
    const DcOpt *o = &s_opts[s_cap_opt];
    const int act = (int)(o->lo + 0.5f), dev = BIND_DEV(o), add = s_cap_add;
    s_cap_opt = -1;
    if (!code) { note_en("Unchanged"); return; }
    if (!dcb_code_ok(dev, code)) { note_en("This key cannot be assigned"); return; }
    if (bind_move_nomouse_on() && bind_kb_move(o) && DCB_IS_MOUSE(code)) { note_en("This key cannot be assigned"); return; }
    const int moved = dcb_assign(BIND_MODE(o), dev, act, code, add);
    if (moved >= 0) note_en("Assigned - taken from another action");
    else note_en("Assigned");
}

int dc_menu_input(int action) {
    if (!s_open) return 0;
    if (s_cap_opt >= 0) return 1;                     /* 04.10 (6): ждём клавишу — навигация стоит (вход ловит main.cpp) */
    switch (action) {
    case DC_MENU_UP:    s_sel = step_sel(-1); break;
    case DC_MENU_DOWN:  s_sel = step_sel(+1); break;
    case DC_MENU_LEFT:  if (fold_is_head(s_sel)) fold_set(s_sel, 0, 0); else if (s_sel >= 0) opt_adjust(&s_opts[s_sel], -1); break;
    case DC_MENU_RIGHT: if (fold_is_head(s_sel)) fold_set(s_sel, 1, 1); else if (s_sel >= 0) opt_adjust(&s_opts[s_sel], +1); break;
    case DC_MENU_OK:
        if (fold_is_head(s_sel)) { fold_set(s_sel, !fold_open(s_sel), 1); break; }   /* 03.11: складной раздел */
        if (s_sel >= 0 && s_opts[s_sel].type == DC_OPT_ACTION && s_opts[s_sel].set)
            s_opts[s_sel].set(1.0f);
        else if (enum_ok_row(s_sel)) s_eok_act(1.0f);  /* 04.11: Give Item - выдать */
        else if (s_sel >= 0 && s_opts[s_sel].type == DC_OPT_BIND)
            bind_start(s_sel, 0);                     /* 04.10 (6): новая клавиша заменит прежние */
        else if (s_sel >= 0 && s_opts[s_sel].type != DC_OPT_HEADER)
            /* Enter / Cross на ЛЮБОЙ строке что-то делает (2026-09-05, игрок:
             * «чтобы и с геймпада и с клавиатуры можно было … применять»):
             * переключатель — щёлкает, перечисление/число — следующий шаг,
             * как в меню ремейков. Раньше на ENUM/INT/FLOAT кнопка молчала. */
            opt_adjust(&s_opts[s_sel], +1);
        break;
    case DC_MENU_BIND_ADD:
        if (s_sel >= 0 && s_opts[s_sel].type == DC_OPT_BIND) bind_start(s_sel, 1);
        break;
    case DC_MENU_BIND_CLEAR:
        if (s_sel >= 0 && s_opts[s_sel].type == DC_OPT_BIND) {
            dcb_clear(BIND_MODE(&s_opts[s_sel]), BIND_DEV(&s_opts[s_sel]), (int)(s_opts[s_sel].lo + 0.5f));
            note_en("Cleared");
        }
        break;
    case DC_MENU_BACK:
        if (is_sub(s_page)) { sub_leave(); break; }   /* 04.10 (6): с подстраницы — на её вкладку */
        dc_menu_close(); break;
    case DC_MENU_PAGE_PREV:
    case DC_MENU_PAGE_NEXT: {
        if (is_sub(s_page)) break;                    /* на подстранице вкладки не листаются */
        int d = (action == DC_MENU_PAGE_NEXT) ? 1 : -1;
        s_page += d;
        if (s_page < 0) s_page = s_page_count - 1;
        if (s_page >= s_page_count) s_page = 0;
        fold_enter();
        s_sel = page_first();
        s_scroll = 0;
        break; }
    default: return 0;
    }
    return 1;
}

/* ---- отрисовка ------------------------------------------------------------ */

#define UI_W 640
#define UI_H 480

/* Цвета в формате нашего слоя: 0xAABBGGRR. */
#define COL_BG      0xE6101214u   /* подложка меню */
#define COL_TITLE   0xFFFFFFFFu
#define COL_ITEM    0xFFC8CDC8u
#define COL_ITEM_ON 0xFFFFFFFFu
#define COL_VALUE   0xFFB4E6B4u
#define COL_HINT    0xFF8C968Cu
#define COL_TAB     0xFF8C968Cu
#define COL_TAB_ON  0xFFFFFFFFu
#define COL_LINE    0x50FFFFFFu
#define COL_SELBG   0x40FFFFFFu

/* Стрелка-треугольник высотой h (dir -1 влево, +1 вправо), из горизонтальных
 * полосок нашего слоя: остриё смотрит от значения наружу. */
static void ui_arrow(int x, int y, int h, int dir, uint32_t col) {
    for (int r = 0; r < h; r++) {
        int w = (r <= h / 2) ? (r + 1) : (h - r);
        if (w < 1) w = 1;
        if (dir > 0) dc_ui_rect(x, y + r, w, 1, col);            /* вертикальная грань слева, остриё вправо */
        else         dc_ui_rect(x + (h / 2 + 1) - w, y + r, w, 1, col);   /* остриё влево */
    }
}

void dc_menu_draw(void) {
    if (!s_open || !s_opts) return;

    const int lh = dc_font_line_height();
    const int x0 = 40, x1 = UI_W - 40;

    dc_ui_rect(0, 0, UI_W, UI_H, COL_BG);

    s_row_hits = 0; s_tab_hits = 0; s_val_x = x1 - 120; s_val_x2 = x1 - 46;

    /* Лента вкладок, как в ремейках: L1/R1 или Q/E переключают. Вкладки —
     * заголовки, жирным. Ширина ленты подгоняется под экран (игрок
     * 2026-09-02: «текст обрезался» — с широким шрифтом GAME уезжал за край):
     * промежуток ужимается, а если и так не влезает — обычное начертание. */
    int tabw[12], sumw = 0, use_bold = 1;
    for (int p = 0; p < s_page_count && p < 12; p++) { tabw[p] = dc_font_text_width_b(dc_tr(s_pages[p])); sumw += tabw[p]; }
    int gap = 26;
    if (s_page_count > 1 && sumw + gap * (s_page_count - 1) > x1 - x0) {
        gap = (x1 - x0 - sumw) / (s_page_count - 1);
        if (gap < 10) {
            use_bold = 0; sumw = 0;
            for (int p = 0; p < s_page_count && p < 12; p++) { tabw[p] = dc_font_text_width(dc_tr(s_pages[p])); sumw += tabw[p]; }
            gap = (x1 - x0 - sumw) / (s_page_count - 1);
            if (gap < 6) gap = 6;
        }
    }
    int tx = x0;
    for (int p = 0; p < s_page_count && p < 12; p++) {
        const char *name = dc_tr(s_pages[p]);
        int w = tabw[p];
        if (p == dc_menu_page_parent()) {                 /* 01.12.2026: on a subpage - its tab, as the styled menu has it */
            dc_ui_rect(tx - 6, 22, w + 12, lh + 6, COL_SELBG);
            if (use_bold) dc_ui_text_b(tx, 24, name, COL_TAB_ON, 1); else dc_ui_text(tx, 24, name, COL_TAB_ON, 1);
        } else {
            if (use_bold) dc_ui_text_b(tx, 24, name, COL_TAB, 0); else dc_ui_text(tx, 24, name, COL_TAB, 0);
        }
        if (s_tab_hits < (int)(sizeof s_tab_hit / sizeof s_tab_hit[0])) {
            DcHit h = { tx - 6, 22, w + 12, lh + 6, p };
            s_tab_hit[s_tab_hits++] = h;
        }
        tx += w + gap;
    }
    dc_ui_rect(x0, 22 + lh + 10, x1 - x0, 1, COL_LINE);

    /* Список опций текущей вкладки. Внизу — три строки: подсказка в две
     * строки (перенос по словам, ничего не обрезается) и строка управления. */
    const int list_top = 22 + lh + 22;
    const int list_bot = UI_H - 3 * (lh + 4) - 18;
    const int row = lh + 6;
    const int rows_fit = (list_bot - list_top) / row;

    int visible = 0;
    for (int i = 0; i < s_count; i++) if (opt_on_page(i)) visible++;

    /* прокрутка так, чтобы выбранная строка была на экране - 01.12.2026: только когда выбор сменился (полосу прокрутки тянут
     * мышью - список стоит, где его поставили) */
    int idx_of_sel = 0, k = 0;
    for (int i = 0; i < s_count; i++) {
        if (!opt_on_page(i)) continue;
        if (i == s_sel) idx_of_sel = k;
        k++;
    }
    if (s_sel != s_sel_seen || s_page != s_page_seen) {
        s_sel_seen = s_sel; s_page_seen = s_page;
        /* up: the headers right above the row come into view with it (the first group's title was left above the edge) */
        int idx_top = idx_of_sel;
        for (int i = s_sel - 1, j = idx_of_sel - 1; i >= 0 && j >= 0; i--) {
            if (!opt_on_page(i)) continue;
            if (s_opts[i].type != DC_OPT_HEADER) break;
            idx_top = j--;
        }
        if (idx_top < s_scroll)                    s_scroll = idx_top;
        if (idx_of_sel >= s_scroll + rows_fit)     s_scroll = idx_of_sel - rows_fit + 1;
    }
    if (s_scroll > visible - rows_fit) s_scroll = visible - rows_fit;
    if (s_scroll < 0) s_scroll = 0;

    int y = list_top;
    k = 0;
    for (int i = 0; i < s_count; i++) {
        if (!opt_on_page(i)) continue;
        int slot = k++;
        if (slot < s_scroll || slot >= s_scroll + rows_fit) continue;
        const DcOpt *o = &s_opts[i];

        if (o->type == DC_OPT_HEADER) {
            dc_ui_text(x0, y, dc_tr(o->title), COL_HINT, 0);
            dc_ui_rect(x0, y + lh + 1, x1 - x0, 1, COL_LINE);
            y += row;
            continue;
        }

        if (s_row_hits < (int)(sizeof s_row_hit / sizeof s_row_hit[0])) {
            DcHit h = { x0 - 8, y - 2, (x1 - x0) + 16, lh + 4, i };
            s_row_hit[s_row_hits++] = h;
        }
        int on = (i == s_sel);
        if (on) dc_ui_rect(x0 - 8, y - 2, (x1 - x0) + 16, lh + 4, COL_SELBG);

        /* Значение прижато к правому краю; вокруг него — стрелки-треугольники
         * в своих колонках, которые не наезжают ни на значение, ни на подпись
         * (игрок 2026-09-02: «стрелочки нормальные нарисуй, чтобы в обе стороны
         * работали и не оверлапились с текстом»). Зоны клика = колонки стрелок. */
        char val[64];
        value_text(o, val, sizeof val);
        int vw = dc_font_text_width(val);
        const int aw = lh / 2 + 2;                 /* ширина/высота треугольника */
        const int right_box = x1 - aw - 2;         /* колонка правой стрелки */
        const int vx1 = right_box - 8;             /* правый край значения */
        const int vx0 = vx1 - vw;
        const int left_box = vx0 - 8 - aw;         /* колонка левой стрелки */
        if (on) { s_val_x = left_box - 6; s_val_x2 = right_box - 6; }
        if (on && o->type != DC_OPT_ACTION) {
            ui_arrow(left_box,  y + (lh - aw) / 2, aw, -1, COL_VALUE);
            ui_arrow(right_box, y + (lh - aw) / 2, aw, +1, COL_VALUE);
        }
        dc_ui_text(vx0, y, val, COL_VALUE, on);

        /* подпись — не длиннее, чем до левой стрелки: режем с многоточием */
        {
            char title[128];
            snprintf(title, sizeof title, "%s", dc_tr(opt_title(o)));
            int maxw = left_box - 10 - x0;
            if (dc_font_text_width(title) > maxw) {
                size_t n = strlen(title);
                while (n > 1) {
                    n--;
                    while (n > 0 && ((unsigned char)title[n] & 0xC0) == 0x80) n--;   /* не рвать UTF-8 */
                    title[n] = 0;
                    char probe[136]; snprintf(probe, sizeof probe, "%s…", title);
                    if (dc_font_text_width(probe) <= maxw) { snprintf(title, sizeof title, "%s", probe); break; }
                }
            }
            dc_ui_text(x0, y, title, on ? COL_ITEM_ON : COL_ITEM, on);
        }
        y += row;
    }

    s_sb_on = 0;
    if (visible > rows_fit) {
        /* полоска прокрутки - 01.12.2026: толстая, бегунок тянется мышью, щелчок по полосе ставит его под мышь (s_sb_*) */
        const int track_h = list_bot - list_top;
        int bar_h = track_h * rows_fit / visible;
        if (bar_h < 16) bar_h = 16;
        const int span = visible - rows_fit;
        const int bar_y = list_top + (track_h - bar_h) * s_scroll / span;
        const int sx = x1 + 14, sw = 6;
        dc_ui_rect(sx, list_top, sw, track_h, COL_LINE);
        dc_ui_rect(sx, bar_y, sw, bar_h, s_sb_drag ? COL_ITEM_ON : COL_VALUE);
        s_sb_on = 1;
        s_sb_x0 = sx - 6; s_sb_x1 = sx + sw + 6; s_sb_y0 = list_top; s_sb_h = track_h;
        s_sb_ty = bar_y; s_sb_th = bar_h; s_sb_n = visible; s_sb_fit = rows_fit;
    }

    /* Подсказка к выбранной строке (до двух строк, перенос по словам — ничего
     * не обрезается) и строка управления. */
    const int hint_y = UI_H - 3 * (lh + 4) - 2;
    dc_ui_rect(x0, hint_y - 10, x1 - x0, 1, COL_LINE);
    if (s_sel >= 0 && s_sel < s_count && opt_hint(&s_opts[s_sel])) {
        char buf[256];
        snprintf(buf, sizeof buf, "%s", dc_tr(opt_hint(&s_opts[s_sel])));
        char line1[256], line2[256];
        line2[0] = 0;
        snprintf(line1, sizeof line1, "%s", buf);
        /* первая строка: отрезаем слова с конца, пока не влезет; в японском и
         * китайском пробелов нет — там режем по знакам (10.09.2026) */
        while (line1[0] && dc_font_text_width(line1) > (x1 - x0)) {
            char *sp = strrchr(line1, ' ');
            if (sp) *sp = 0; else utf8_pop(line1);
        }
        size_t used = strlen(line1);
        if (used < strlen(buf)) {
            const char *rest = buf + used;
            while (*rest == ' ') rest++;
            snprintf(line2, sizeof line2, "%s", rest);
            /* вторая строка: если и она длиннее — режем с многоточием (по словам
             * или по знакам, не разрывая UTF-8) */
            while (line2[0] && dc_font_text_width(line2) > (x1 - x0)) {
                size_t n = strlen(line2);
                if (n >= 3 && strcmp(line2 + n - 3, "…") == 0) line2[n - 3] = 0;
                char *sp = strrchr(line2, ' ');
                if (sp) *sp = 0; else utf8_pop(line2);
                strncat(line2, "…", sizeof line2 - strlen(line2) - 1);
            }
        }
        dc_ui_text(x0, hint_y, line1, COL_HINT, 0);
        if (line2[0]) dc_ui_text(x0, hint_y + lh + 2, line2, COL_HINT, 0);
    }

    const int help_y = hint_y + 2 * (lh + 2) + 2;
    if (note_live()) {
        dc_ui_text(x0, help_y, s_note, COL_VALUE, 0);
    } else {
        /* Строка управления — группы через три пробела. Не влезает (длинные
         * языки; русская не влезала и раньше) — снимаем группы с конца целиком,
         * а не режем посреди слова краем экрана. */
        char help[256];
        /* 01.12.2026: the gamepad was the last thing pressed (dc_menu_set_dev) - its buttons, as the styled menu shows them */
        snprintf(help, sizeof help, "%s",
                 dc_tr(dc_menu_dev() ? "L1/R1 tabs   D-pad select   Left/Right change   Cross/A confirm   Circle/B back"
                                 : "TAB/Q tabs   arrows/WASD select   ENTER change   ESC back   |   L1/R1   Cross   Circle"));
        while (help[0] && dc_font_text_width(help) > (x1 - x0)) {
            char *cut = NULL;
            for (char *p = strstr(help, "   "); p; p = strstr(p + 1, "   ")) cut = p;
            if (!cut) break;
            *cut = 0;
            size_t n = strlen(help);
            while (n && (help[n - 1] == ' ' || help[n - 1] == '|')) help[--n] = 0;
        }
        dc_ui_text(x0, help_y, help, COL_HINT, 0);
    }
}

/* ---- мышь ------------------------------------------------------------------
 * Наведение подсвечивает строку, щелчок по строке меняет значение (по правой
 * половине — вперёд, по левой — назад, как по стрелкам), щелчок по вкладке
 * переключает её, колесо прокручивает список. */
static int hit_test(const DcHit *a, int n, int x, int y) {
    for (int i = 0; i < n; i++)
        if (x >= a[i].x && x < a[i].x + a[i].w &&
            y >= a[i].y && y < a[i].y + a[i].h) return a[i].idx;
    return -1;
}

int dc_menu_mouse(int x, int y, int click, int wheel) {
    if (!s_open) return 0;

    if (wheel) {
        if (s_cap_opt < 0) s_sel = step_sel(wheel > 0 ? -1 : +1);
        return 1;
    }

    /* 01.12.2026: the scrollbar - a click on it takes the thumb (on the bar beside it - the thumb comes under the mouse), and it
     * follows the mouse while the left button is held (main.cpp passes only the click, the button is asked from SDL) */
    const int held = (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK) != 0;
    if (s_sb_drag && (!held || !s_sb_on)) s_sb_drag = 0;
    if (s_sb_drag) { sb_to(y); s_mx = x; s_my = y; return 1; }
    if (click && s_cap_opt < 0 && s_sb_on && x >= s_sb_x0 && x < s_sb_x1 && y >= s_sb_y0 && y < s_sb_y0 + s_sb_h) {
        s_sb_grab = (y >= s_sb_ty && y < s_sb_ty + s_sb_th) ? y - s_sb_ty : s_sb_th / 2;
        s_sb_drag = 1;
        sb_to(y);
        s_mx = x; s_my = y; s_mprimed = 1;
        dc_menu_set_dev(0);
        return 1;
    }
    /* 01.12.2026: a cursor at rest takes nothing - the keys, the gamepad and the wheel keep their row */
    const int moved = s_mprimed && (x != s_mx || y != s_my);
    s_mx = x; s_my = y; s_mprimed = 1;
    if (!moved && !click) return 1;
    dc_menu_set_dev(0);                               /* мышь - подсказки клавиатуры */

    int tab = hit_test(s_tab_hit, s_tab_hits, x, y);
    if (tab >= 0) {
        if (click) dc_menu_set_page(tab);             /* 01.12.2026: from a subpage too (back to the tab first) */
        return 1;
    }

    int row = hit_test(s_row_hit, s_row_hits, x, y);
    if (row >= 0) {
        s_sel = row;                                  /* подсветка по наведению */
        if (click) {
            const DcOpt *o = &s_opts[row];
            if (s_cap_opt >= 0) return 1;                     /* 04.10 (6): ждём клавишу — щелчок ловит main.cpp */
            if (fold_is_head(row))             { fold_set(row, !fold_open(row), 1); return 1; }   /* 03.11 */
            if (o->type == DC_OPT_BIND)        { bind_start(row, 0); return 1; }
            if (o->type == DC_OPT_ACTION)      { if (o->set) o->set(1.0f); }
            else if (enum_ok_row(row) && x < s_val_x) s_eok_act(1.0f);   /* 04.11: по названию Give Item - выдать */
            else if (x >= s_val_x2)            opt_adjust(o, +1);  /* колонка правой стрелки */
            else if (x >= s_val_x && x < s_val_x + 26) opt_adjust(o, -1);  /* колонка левой стрелки */
            else if (x > s_val_x)              opt_adjust(o, +1);  /* по самому значению — вперёд */
            else if (o->type == DC_OPT_BOOL)   opt_adjust(o, +1);  /* клик по названию */
        }
        return 1;
    }
    return 1;   /* пока меню открыто, мышь принадлежит ему целиком */
}

/* ---- для меню в стиле экранов запуска (dc_splash.cpp, 10.09.2026) ---------- */

static int s_dev_pad;   /* последним жали геймпад — подсказки внизу под него */

int  dc_menu_page(void) { return s_page; }
int  dc_menu_page_count(void) { return s_page_count; }
const char *dc_menu_page_key(int page) { return (page >= 0 && page < s_page_count) ? s_pages[page] : ""; }
int  dc_menu_sel_opt(void) { return s_sel; }
int  dc_menu_sel_type(void) { return (s_open && s_sel >= 0 && s_sel < s_count) ? (int)s_opts[s_sel].type : -1; }
void dc_menu_set_dev(int pad) { s_dev_pad = pad ? 1 : 0; }
int  dc_menu_dev(void) { return s_dev_pad; }

/* Строки текущей вкладки; значение — ключом (как в value_text, до перевода). */
int dc_menu_rows(DcMenuRow *out, int max) {
    int n = 0;
    for (int i = 0; i < s_count && n < max; i++) {
        if (!opt_on_page(i)) continue;
        const DcOpt *o = &s_opts[i];
        DcMenuRow *r = &out[n++];
        r->opt = i; r->type = o->type; r->title = opt_title(o); r->hint = opt_hint(o);
        r->value_key = NULL; r->value_num[0] = 0; r->choices = NULL;
        r->bind_dev = 0; r->bind_n = 0; r->bind_fixed = 0; r->capturing = 0;
        r->fold = fold_is_head(i) ? 1 + fold_open(i) : 0;    /* 03.11: складной раздел */
        const float v = o->get ? o->get() : 0.0f;
        r->num_v = v; r->num_lo = o->lo; r->num_hi = o->hi;   /* 11.10: ползунок числовой строки */
        switch (o->type) {
        case DC_OPT_DEVICE: {                                 /* 04.10 (6): «2.» цифрами атласа + подпись типа */
            const int slot = (int)(v + 0.5f);
            r->value_key = s_dev_label ? s_dev_label(slot) : "Auto";
            if (slot > 0) snprintf(r->value_num, sizeof r->value_num, "%d.", slot);
            r->choices = o->choices;                          /* все подписи — колонка под самую широкую */
            break; }
        case DC_OPT_BIND: {                                   /* 04.10 (6): входы действия — коды и подписи */
            r->bind_dev = BIND_DEV(o);
            int c[DCB_MAX];
            const int k = dcb_get(BIND_MODE(o), r->bind_dev, (int)(o->lo + 0.5f), c);
            for (int j = 0; j < k && j < 4; j++) { r->bind_code[j] = c[j]; r->bind_lbl[j] = dcb_code_label(c[j]); }
            r->bind_n = (k < 4) ? k : 4;
            {   /* 01.11: неизменные входы (Esc...) - следом, кроме уже назначенных */
                int f[2];
                const int nf = dcb_fixed(r->bind_dev, (int)(o->lo + 0.5f), f);
                for (int j = 0; j < nf && r->bind_n < 6; j++) {
                    int dup = 0;
                    for (int q = 0; q < r->bind_n; q++) if (r->bind_code[q] == f[j]) dup = 1;
                    if (dup) continue;
                    r->bind_code[r->bind_n] = f[j]; r->bind_lbl[r->bind_n] = dcb_code_label(f[j]);
                    r->bind_n++; r->bind_fixed++;
                }
            }
            r->capturing = (s_cap_opt == i);
            break; }
        case DC_OPT_BOOL:
            r->value_key = (v >= 0.5f) ? "On" : "Off";
            break;
        case DC_OPT_ENUM: {
            int idx = (int)(v + 0.5f), cnt = 0;
            while (o->choices && o->choices[cnt]) cnt++;
            if (idx < 0) idx = 0;
            if (cnt && idx >= cnt) idx = cnt - 1;
            r->value_key = cnt ? o->choices[idx] : NULL;
            r->choices = o->choices;
            break; }
        case DC_OPT_INT:
        case DC_OPT_FLOAT:
            num_text(o, v, r->value_num, sizeof r->value_num);
            r->value_key = edge_label(o, v);              /* 02.11 ночь: подпись края - словом атласа, число - для ширины колонки */
            break;
        default:
            break;
        }
    }
    return n;
}

const char *dc_menu_note_key(void) {
    if (!note_live()) return NULL;
    return s_note_key;
}

void dc_menu_hover(int opt) {
    if (s_cap_opt >= 0) return;                       /* 04.10 (6): ждём клавишу — строка не уезжает */
    if (opt >= 0 && opt < s_count && opt_on_page(opt) && opt_selectable(opt)) s_sel = opt;
}

/* Щелчок по строке: как у прежней мыши — стрелки меняют значение назад и
 * вперёд, само значение — вперёд, подпись переключателя — щёлкает его. */
void dc_menu_click(int opt, int dir) {
    if (opt < 0 || opt >= s_count || !opt_on_page(opt) || !opt_selectable(opt)) return;
    if (s_cap_opt >= 0) return;                       /* 04.10 (6): ждём клавишу — щелчок ловит main.cpp */
    s_sel = opt;
    const DcOpt *o = &s_opts[opt];
    if (fold_is_head(opt)) { fold_set(opt, !fold_open(opt), 1); return; }   /* 03.11: складной раздел */
    if (o->type == DC_OPT_BIND) { bind_start(opt, 0); return; }
    if (o->type == DC_OPT_ACTION) { if (o->set) o->set(1.0f); return; }
    if (!dir && enum_ok_row(opt)) { s_eok_act(1.0f); return; }   /* 04.11: щелчок по названию Give Item - выдать */
    if (dir) opt_adjust(o, dir);
    else if (o->type == DC_OPT_BOOL) opt_adjust(o, +1);
}

/* 11.10.2026: ползунок числовой строки - значение с полосы (мышь), к шагу строки и в её пределы. */
void dc_menu_set_value(int opt, float v) {
    if (opt < 0 || opt >= s_count || !opt_on_page(opt) || !opt_selectable(opt)) return;
    if (s_cap_opt >= 0) return;
    const DcOpt *o = &s_opts[opt];
    if ((o->type != DC_OPT_INT && o->type != DC_OPT_FLOAT) || !o->get || !o->set) return;
    s_sel = opt;
    if (o->step > 0.0f) v = o->lo + floorf((v - o->lo) / o->step + 0.5f) * o->step;
    if (v < o->lo) v = o->lo;
    if (v > o->hi) v = o->hi;
    if (fabsf(v - o->get()) < 1e-4f) return;
    o->set(v);
}

/* ---- «Restore Defaults» вкладки (11.10.2026, игрок: «у каждого раздела сделай кнопку - сбросить до дефолта») -------------
 * Умолчание - то, с чем игра приходит к игроку: настройки установщика (rebuild.ps1 кладёт dc_user.cfg дева в
 * mod\config, установщик - в data и ещё раз в пакет данных программы как embed/dc_user_default.cfg). Установленная
 * игра читает копию из пакета, дев - тот же файл установщика в Dev_Clean\Installer\_source\mod\config; строки нет - поле def
 * таблицы. Язык не сбрасывается (он выбран на своём экране), выбор геймпада тоже; видимые строки без ключа
 * (Crosshair, Window Size) сбрасывают свою скрытую строку. Ключ отката DC_MENU_RESET_INSTALL=0 - только поле def. */
#if defined(MCM_NO_IMGUI) || defined(DC_EMBEDDED_ASSETS)
const unsigned char *dc_embedded(const char *name, unsigned *size);
#endif
#define DEF_MAX 256
static char  s_def_key[DEF_MAX][32];
static float s_def_val[DEF_MAX];
static int   s_def_n = -1;
static void defaults_parse(const char *t, size_t n) {
    size_t i = 0;
    while (i < n && s_def_n < DEF_MAX) {
        size_t e = i;
        while (e < n && t[e] != '\n') e++;
        char line[96];
        size_t k = e - i; if (k >= sizeof line) k = sizeof line - 1;
        memcpy(line, t + i, k); line[k] = 0;
        i = e + 1;
        char *eq = strchr(line, '=');
        if (!eq || eq == line || (size_t)(eq - line) >= sizeof s_def_key[0]) continue;
        *eq = 0;
        snprintf(s_def_key[s_def_n], sizeof s_def_key[0], "%s", line);
        s_def_val[s_def_n] = (float)atof(eq + 1);
        s_def_n++;
    }
}
static void defaults_load(void) {
    if (s_def_n >= 0) return;
    s_def_n = 0;
    const char *e = getenv("DC_MENU_RESET_INSTALL");
    if (e && *e == '0') { fprintf(stderr, "dc_settings: defaults - the table only (DC_MENU_RESET_INSTALL=0)\n"); return; }
    const char *src = "none";
#if defined(MCM_NO_IMGUI) || defined(DC_EMBEDDED_ASSETS)
    unsigned sz = 0;
    const unsigned char *p = dc_embedded("dc_user_default.cfg", &sz);
    if (p && sz) { defaults_parse((const char *)p, sz); src = "the program (dc_user_default.cfg)"; }
#else
    /* 10.12.2026 (игрок: «новые умолчания, рестор»): прежний путь вёл в старую копию Installer\_source от 18.10, игрок её
     * удалил. Теперь - свежие умолчания установщика дева; от папки запуска Dev_Clean и Play_Dev путь один и тот же. */
    static const char *const cand[] = { "dc_user_default.cfg", "..\\..\\Dev_Clean\\Installer\\_source\\mod\\config\\dc_user.cfg" };
    for (int c = 0; c < 2 && !s_def_n; c++) {
        FILE *f = fopen(cand[c], "rb");
        if (!f) continue;
        static char buf[16384];
        const size_t n = fread(buf, 1, sizeof buf, f);
        fclose(f);
        defaults_parse(buf, n);
        src = cand[c];
    }
#endif
    fprintf(stderr, "dc_settings: defaults - %d values from %s\n", s_def_n, src);
}
static float default_of(const DcOpt *o, const char *key) {
    for (int i = 0; i < s_def_n; i++)
        if (strcmp(s_def_key[i], key) == 0) return s_def_val[i];
    return o->def;
}
static int extra_reset(const char *key) {
    for (size_t i = 0; i < sizeof s_extra / sizeof s_extra[0]; i++) {
        if (strcmp(s_extra[i].id, key) != 0) continue;
        float d = s_extra[i].d;
        for (int k = 0; k < s_def_n; k++) if (strcmp(s_def_key[k], key) == 0) d = s_def_val[k];
        if (fabsf(s_extra[i].v - d) <= 1e-4f) return 0;
        extra_set(key, d);
        return 1;
    }
    return 0;
}
void dc_menu_reset_page(int page) {
    defaults_load();
    int n = 0;
    for (int i = 0; i < s_count; i++) {
        const DcOpt *o = &s_opts[i];
        if (o->page != page) continue;
        if (o->type != DC_OPT_BOOL && o->type != DC_OPT_ENUM && o->type != DC_OPT_INT && o->type != DC_OPT_FLOAT) continue;
        if (o->id && strcmp(o->id, "ui.lang") == 0) continue;
        const char *twin = o->id ? NULL : (strcmp(o->title, "Crosshair") == 0 ? "hud.reticle" :
                                           strcmp(o->title, "Window Size") == 0 ? "scr.res" : NULL);
        /* 15.10: «Movement» показывает выбор текущего типа игры - сбрасываются строки обоих (inp.move.m / inp.move.o);
         * 21.10 вечер - строка называется «Movement Type» */
        const char *twin2 = NULL;
        if (!o->id && strcmp(o->title, "Movement Type") == 0) { twin = "inp.move.m"; twin2 = "inp.move.o"; }
        /* 09.12.2026: «Weapon Damage» - так же, строки обоих типов игры */
        if (!o->id && strcmp(o->title, "Weapon Damage") == 0) { twin = "game.wdmg.m"; twin2 = "game.wdmg.o"; }
        if (!o->id && !twin) continue;
        for (int k = 0; k < 2; k++) {
            const char *tw = k ? twin2 : twin;
            if (k && !tw) break;
            const DcOpt *t = o;
            if (tw) {
                t = NULL;
                for (int j = 0; j < s_count; j++) if (s_opts[j].id && strcmp(s_opts[j].id, tw) == 0) t = &s_opts[j];
                if (!t) continue;
            }
            if (!t->set) continue;
            const float v = default_of(t, t->id);
            if (!t->get || fabsf(t->get() - v) > 1e-4f) { t->set(v); n++; }
        }
    }
    /* 13.12.2026: our rows on this tab - as a new install has them (dc_user_default.cfg; a key not there - the d of s_extra) */
    for (int i = 0; s_all_key && s_opts == s_all && i < s_count; i++)
        if (s_all_key[i] && s_opts[i].page == page) n += extra_reset(s_all_key[i]);
    fprintf(stderr, "dc_settings: page %d back to the defaults, changed %d\n", page, n);
    note_en("Restored the default settings");
}

/* 04.12.2026 (player: "can you optimise the rendering? I want more frames on the Deck"): FASTER ON STEAM DECK - a row of
 * GRAPHICS that turns the heavy settings down in one press. Render Resolution to 720p (the Deck's screen has 800 rows: 960p
 * shades 1.44 times its pixels, 1200p 2.25 times, 720p 0.81), Anti-Aliasing to FXAA (MSAA shades the raster per sample, SMAA
 * and CMAA2 are passes of their own), Ambient Occlusion to Low; Shadows, Lamp Haze and Materials off; of ours Smooth Outlines, Surface Relief and
 * Close-Up Detail - the costliest parts of dc_raster.frag, which leave the shader when off (gpu_vk_raster.cpp raster_fx_mask).
 * What is lower already stays; the light touches (contact shadows, rim light, depth haze, halo, sharpening) stay on. main.cpp's
 * rows are found by their keys and their choices by name, through their own set() - as the tab's Restore Defaults does it;
 * a row or a choice not there is left alone. Each setting can be changed back by hand afterwards. */
static const DcOpt *opt_by_id(const char *id) {
    for (int i = 0; i < s_count; i++) if (s_opts[i].id && strcmp(s_opts[i].id, id) == 0) return &s_opts[i];
    return NULL;
}
static int choice_of(const DcOpt *o, const char *name) {
    for (int k = 0; o->choices && o->choices[k]; k++) if (strcmp(o->choices[k], name) == 0) return k;
    return -1;
}
/* an ENUM row to the choice `to`: above - when the present one is further down the list (or Auto), else - when it is not Off */
static int fast_choice(const char *id, const char *to, int above) {
    const DcOpt *o = opt_by_id(id);
    if (!o || o->type != DC_OPT_ENUM || !o->get || !o->set) return 0;
    const int t = choice_of(o, to), cur = (int)(o->get() + 0.5f);
    if (t < 0 || cur == t) return 0;
    if (above ? !(cur > t || cur == choice_of(o, "Auto")) : cur == choice_of(o, "Off")) return 0;
    o->set((float)t);
    return 1;
}
/* a row off: a switch - 0, a list - its Off, a number - its least */
static int fast_off(const char *id) {
    const DcOpt *o = opt_by_id(id);
    if (!o || !o->get || !o->set) return 0;
    float off;
    if (o->type == DC_OPT_BOOL) off = 0.0f;
    else if (o->type == DC_OPT_ENUM) { const int k = choice_of(o, "Off"); if (k < 0) return 0; off = (float)k; }
    else if (o->type == DC_OPT_INT || o->type == DC_OPT_FLOAT) off = o->lo;
    else return 0;
    if (fabsf(o->get() - off) < 1e-4f) return 0;
    o->set(off);
    return 1;
}
/* 22.12.2026: the costliest of ours, off - here and in the first start check of a weak graphics card (main.cpp gfx_autolow_apply:
 * it lowered only the settings of the original, and integrated graphics kept these three on); and Dynamic Resolution on */
int dc_cfg_extra_heavy_off(void) {
    static const char *const ours[] = { "gfx.texedge", "gfx.relief", "gfx.detail" };
    int n = 0;
    for (size_t i = 0; i < sizeof ours / sizeof ours[0]; i++)
        if (dc_cfg_extra(ours[i], 0.0f) > 0.0f) { extra_set(ours[i], 0.0f); n++; }
    if (dc_cfg_extra("gfx.dynres", 0.0f) < 0.5f) { extra_set("gfx.dynres", 1.0f); n++; }
    return n;
}
/* 09.12.2026: the room mist and the gun smoke stay as they are - one pass over the pixels and a few hundred particles, light for the Deck */
static void mine_fast(float v) {
    (void)v;
    int n = fast_choice("scr.render", "720p", 1) + fast_choice("gfx.aa", "FXAA", 0) + fast_choice("gfx.ao", "Low", 1);
    n += fast_off("gfx.shadows") + fast_off("gfx.haze") + fast_off("gfx.materials");
    n += dc_cfg_extra_heavy_off();
    fprintf(stderr, "dc_settings: Faster on Steam Deck, changed %d\n", n);
    note_en(n ? "Lighter settings for Steam Deck are on" : "These settings are already light");
}

void dc_menu_set_page(int page) {
    if (page < 0 || page >= s_page_count || page == s_page) return;
    if (s_cap_opt >= 0) return;                       /* 04.10 (6): ждём клавишу */
    if (is_sub(s_page)) sub_leave();                  /* щелчок по вкладке с подстраницы */
    if (page == s_page) return;
    s_page = page;
    fold_enter();
    s_sel = page_first();
    s_scroll = 0;
}
