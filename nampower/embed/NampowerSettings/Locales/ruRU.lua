if GetLocale() ~= "ruRU" then return end

local L = Nampower.L

L["Enable Per Character Settings"] = "Включить настройки для каждого персонажа"
L["Whether to use per character settings for all of the NP_ settings.  This will cause settings saved in your character's NampowerSettings.lua to override any global settings in Config.wtf."] = "Использовать отдельные настройки для каждого персонажа для всех параметров NP_. Настройки, сохранённые в файле NampowerSettings.lua персонажа, будут переопределять глобальные настройки из Config.wtf."

L["Queue Cast Time Spells"] = "Очередь заклинаний со временем чтения"
L["Whether to enable spell queuing for spells with a cast time"] = "Включить постановку в очередь заклинаний со временем чтения"

L["Queue Instant Spells"] = "Очередь мгновенных заклинаний"
L["Whether to enable spell queuing for instant cast spells tied to gcd"] = "Включить постановку в очередь мгновенных заклинаний, связанных с ГКД"

L["Queue On Swing Spells"] = "Очередь заклинаний при ударе"
L["Whether to enable on swing spell queuing"] = "Включить постановку в очередь заклинаний, применяемых при следующем ударе"

L["Queue Channeling Spells"] = "Очередь заклинаний с поддержанием"
L["Whether to enable channeling spell queuing"] = "Включить постановку в очередь заклинаний с поддержанием"

L["Queue Targeting Spells"] = "Очередь заклинаний по области"
L["Whether to enable terrain targeting spell queuing"] = "Включить постановку в очередь заклинаний, применяемых по области"

L["Queue Spells Coming Off Cooldown"] = "Очередь заклинаний после восстановления"
L["Whether to enable spell queuing for spells coming off cooldown"] = "Включить постановку в очередь заклинаний, у которых заканчивается время восстановления"

L["Queue Windows"] = "Окна очереди"
L["How much time in ms you have before a cast ends to queue different types of spells"] = "Сколько миллисекунд (мс) до окончания применения отводится на постановку в очередь различных типов заклинаний"

L["Spell Queue Window (ms)"] = "Окно очереди заклинаний (мс)"
L["The window in ms before a cast finishes where the next will get queued"] = "Окно в миллисекундах до окончания применения, в котором следующее заклинание будет поставлено в очередь"

L["On Swing Buffer Cooldown (ms)"] = "Время восстановления буфера удара (мс)"
L["The cooldown time in ms after an on swing spell before you can queue on swing spells"] = "Время в миллисекундах после заклинания, применяемого при ударе, в течение которого нельзя поставить в очередь следующее такое заклинание"

L["Channel Queue Window (ms)"] = "Окно очереди поддержания (мс)"
L["The window in ms before a channel finishes where the next will get queued"] = "Сколько миллисекунд до окончания поддержания отводится на постановку следующего заклинания в очередь"

L["Targeting Queue Window (ms)"] = "Окно очереди заклинаний по области (мс)"
L["The window in ms before a terrain targeting spell finishes where the next will get queued"] = "Окно в миллисекундах до окончания заклинания по области, в котором следующее заклинание будет поставлено в очередь"

L["Cooldown Queue Window (ms)"] = "Окно очереди после восстановления (мс)"
L["The window in ms before a spell coming off cooldown finishes where the next will get queued"] = "Окно в миллисекундах до окончания времени восстановления заклинания, в котором оно будет поставлено в очередь"

L["Cast Options"] = "Параметры применения"
L["Options for controlling casting behavior"] = "Параметры, управляющие поведением при применении заклинаний"

L["QOL Options"] = "Параметры удобства"
L["Quality of life options to prevent common issues"] = "Параметры удобства для предотвращения типичных проблем"
L["Chat Bubbles"] = "Речевые пузыри"
L["Chat bubble options"] = "Параметры речевых пузырей"
L["Chat Bubbles (Say/Yell)"] = "Речевые пузыри (сказать/крик)"
L["Whether to enable chat bubbles for /say and /yell messages."] = "Включить речевые пузыри для сообщений /say и /yell."
L["Chat Bubbles (Party)"] = "Речевые пузыри (группа)"
L["Whether to enable chat bubbles for /party messages."] = "Включить речевые пузыри для сообщений /party."
L["Chat Bubbles (Whisper)"] = "Речевые пузыри (шёпот)"
L["Whether to enable chat bubbles for /whisper messages."] = "Включить речевые пузыри для сообщений /whisper."
L["Chat Bubbles (Raid)"] = "Речевые пузыри (рейд)"
L["Whether to enable chat bubbles for /raid messages."] = "Включить речевые пузыри для сообщений /raid."
L["Chat Bubbles (Battleground)"] = "Речевые пузыри (поле боя)"
L["Whether to enable chat bubbles for battleground messages."] = "Включить речевые пузыри для сообщений на поле боя."
L["Chat Bubble Distance"] = "Дальность речевых пузырей"
L["The distance in yards to show chat bubbles"] = "Расстояние в ярдах, на котором отображаются речевые пузыри"

L["Advanced options"] = "Дополнительные параметры"
L["Collection of various advanced options"] = "Набор различных дополнительных параметров"

L["Double Cast to End Channel Early"] = "Двойное нажатие для досрочного завершения поддержания"
L["Whether to allow double casting a spell within 350ms to end channeling on the next tick.  Takes into account your ChannelLatencyReductionPercentage."] = "Позволяет дважды применить заклинание в течение 350 мс, чтобы завершить поддержание на следующем такте. Учитывает параметр ChannelLatencyReductionPercentage."

L["Quickcast Targeting Spells on Double Cast"] = "Быстрое применение заклинаний по области двойным нажатием"
L["Allows casting targeting spells by attempting to cast them twice as opposed to the default client behavior which cancels the targeting indicator"] = "Позволяет применять заклинания по области повторной попыткой применения вместо стандартного поведения клиента, отменяющего указатель цели"

L["Interrupt Channels Outside Queue Window"] = "Разрешить прерывать поддержание вне окна очереди"
L["Whether to allow interrupting channels (the original client behavior) when trying to cast a spell outside the channeling queue window"] = "Разрешить прерывать поддержание (стандартное поведение клиента) при попытке применить заклинание вне окна очереди заклинаний с поддержанием"

L["Retry Server Rejected Spells"] = "Повторять отклонённые сервером заклинания"
L["Whether to retry spells that are rejected by the server for these reasons: SPELL_FAILED_ITEM_NOT_READY, SPELL_FAILED_NOT_READY, SPELL_FAILED_SPELL_IN_PROGRESS"] = "Повторять заклинания, отклонённые сервером по причинам SPELL_FAILED_ITEM_NOT_READY, SPELL_FAILED_NOT_READY и SPELL_FAILED_SPELL_IN_PROGRESS"

L["Quickcast Targeting Spells"] = "Быстрое применение заклинаний по области"
L["Whether to enable quick casting for ALL spells with terrain targeting"] = "Включить быстрое применение для ВСЕХ заклинаний, применяемых по области"

L["Replace Matching Non GCD Category"] = "Заменять заклинания той же категории вне ГКД"
L["Whether to replace any queued non gcd spell when a new non gcd spell with the same non zero StartRecoveryCategory is cast.  Most trinkets and spells are category 0 which are ignored by this setting.  The primary use case is to switch which potion you have queued."] = "Заменять заклинание в очереди, не связанное с ГКД, если применяется новое такое заклинание с той же ненулевой категорией восстановления (StartRecoveryCategory). Большинство аксессуаров и заклинаний относятся к категории 0 и не затрагиваются этим параметром. Основное применение — смена зелья, поставленного в очередь."

L["Optimize Buffer Using Packet Timings"] = "Оптимизировать буфер по времени пакетов"
L["Whether to attempt to optimize your buffer using your latency and server packet timings"] = "Пытаться оптимизировать буфер с учётом задержки и времени пакетов сервера"

L["Minimum Buffer Time (ms)"] = "Минимальное время буфера (мс)"
L["The minimum buffer delay in ms added to each cast"] = "Минимальная задержка буфера в миллисекундах, добавляемая к каждому применению"

L["Non GCD Buffer Time (ms)"] = "Время буфера вне ГКД (мс)"
L["The buffer delay in ms added AFTER each cast that is not tied to the gcd"] = "Задержка буфера в миллисекундах, добавляемая ПОСЛЕ каждого применения, не связанного с ГКД"

L["Max Buffer Increase (ms)"] = "Максимальное увеличение буфера (мс)"
L["The maximum amount of time in ms to increase the buffer by when the server rejects a cast"] = "Максимальное время в миллисекундах, на которое может увеличиваться буфер при отклонении применения сервером"

L["Channel Latency Reduction (%)"] = "Сокращение задержки поддержания (%)"
L["The percentage of your latency to subtract from the end of a channel duration to optimize cast time while hopefully not losing any ticks"] = "Процент задержки, вычитаемый из конца длительности поддержания, чтобы сократить время применения, по возможности не теряя тактов"

L["Queued Spell Display Options"] = "Отображение заклинания в очереди"
L["Options for displaying an icon for the queued spell"] = "Параметры отображения значка заклинания, поставленного в очередь"

L["Display queued spell icon"] = "Показывать значок заклинания в очереди"
L["Whether to display an icon of the queued spell"] = "Отображать значок заклинания, поставленного в очередь"

L["Icon size"] = "Размер значка"
L["Change the spell icon size"] = "Изменение размера значка заклинания"

L["Allow dragging"] = "Разрешить перетаскивание"
L["Whether to allow interaction with the queued spell icon so you can move it around"] = "Разрешить взаимодействие со значком заклинания в очереди, чтобы его можно было перемещать"

L["Reset Position"] = "Сбросить положение"
L["Reset the position of the queued spell icon"] = "Сбросить положение значка заклинания в очереди"

L["Show/Hide for positioning"] = "Показать/скрыть для настройки"
L["Test the queued spell icon and position it to your liking"] = "Показать значок заклинания в очереди и разместить его по своему вкусу"

L["Prevent Right Click Target Change"] = "Запретить смену цели правой кнопкой"
L["Whether to prevent right-clicking from changing your current target when in combat.  If you don't have a target right click will still change your target even with this on.  This is mainly to prevent accidentally changing targets in combat when trying to adjust your camera."] = "Запретить правой кнопке менять текущую цель в бою. При отсутствии цели правая кнопка всё равно сменит её, даже если параметр включён. В основном предотвращает случайную смену цели в бою при настройке камеры."

L["Nameplate Distance"] = "Дальность табличек с именами"
L["The distance in yards to show nameplates"] = "Расстояние в ярдах, на котором отображаются таблички с именами"

L["Spam Protection"] = "Защита от спама"
L["Whether to enable spam protection functionality that blocks spamming spells while waiting for the server to respond to your initial cast due to issues spamming can cause"] = "Включить защиту от спама, которая блокирует многократное применение заклинаний в ожидании ответа сервера на первоначальное применение, чтобы избежать проблем, вызываемых спамом"

L["Prevent Right Click PvP Attack"] = "Запретить PvP-атаку правой кнопкой"
L["Whether to prevent right-clicking on PvP flagged players to avoid accidental PvP attacks"] = "Запретить правый клик по игрокам с PvP-флагом, чтобы избежать случайных PvP-атак"

L["Prevent Mounting When Buff Capped"] = "Запретить посадку верхом при лимите эффектов"
L["Whether to prevent mounting when you have 32 buffs (buff capped) and are not already mounted. This prevents the issue where you mount but cannot dismount because the mount aura fails to apply due to the buff cap. When blocked, displays an error message."] = "Запретить садиться верхом, когда у вас 32 положительных эффекта (достигнут лимит) и вы ещё не верхом. Это предотвращает ситуацию, когда сесть верхом можно, а слезть нельзя, так как аура средства передвижения не применяется из-за лимита эффектов. При блокировке показывается сообщение об ошибке."

L["Enable Enhanced Tooltips"] = "Включить улучшенные подсказки"
L["Whether to enable nampower's tooltip additions such as spell proc chance, ICD, and item cooldown text."] = "Включить дополнения nampower в подсказках: шанс срабатывания заклинания, внутреннее время восстановления (ICD) и текст времени восстановления предметов."

L["Unit Event Filters"] = "Фильтры событий юнитов"
L["Controls which unit identifiers trigger unit events (UNIT_HEALTH, UNIT_COMBAT, etc.). In the base game the same event can fire multiple times for the same unit, once per identifying string (e.g. 'party1', 'raid1', 'mouseover'). Disabling unused identifiers reduces redundant event calls. Note: 'player', 'target', and 'pet' (your own pet) always trigger regardless of these settings, as they are critical."] = "Определяет, какие идентификаторы юнитов вызывают события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.). В базовой игре одно и то же событие может срабатывать для одного юнита несколько раз — по разу на каждую строку-идентификатор (например, 'party1', 'raid1', 'mouseover'). Отключение неиспользуемых идентификаторов сокращает количество лишних вызовов событий. Примечание: 'player', 'target' и 'pet' (ваш питомец) срабатывают всегда независимо от этих параметров, так как являются критически важными."

L["Enable Pet Unit Events"] = "Включить события питомцев"
L["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for party and raid pet identifiers ('party1pet', 'raid1pet', etc.). Party pets additionally require Enable Party Unit Events to be on; raid pets additionally require Enable Raid Unit Events to be on. Your own pet ('pet') always fires events regardless of this setting."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.) для идентификаторов питомцев группы и рейда ('party1pet', 'raid1pet' и т. д.). Для питомцев группы также должен быть включён параметр «Включить события группы», для питомцев рейда — «Включить события рейда». Ваш питомец ('pet') вызывает события всегда независимо от этого параметра."

L["Enable Party Unit Events"] = "Включить события группы"
L["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for party member identifiers ('party1', 'party2', 'party3', 'party4'). Also required alongside Enable Pet Unit Events for party pet identifiers to fire."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.) для идентификаторов участников группы ('party1', 'party2', 'party3', 'party4'). Также требуется вместе с параметром «Включить события питомцев» для срабатывания идентификаторов питомцев группы."

L["Enable Raid Unit Events"] = "Включить события рейда"
L["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for raid member identifiers ('raid1' through 'raid40'). Also required alongside Enable Pet Unit Events for raid pet identifiers to fire."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.) для идентификаторов участников рейда ('raid1'–'raid40'). Также требуется вместе с параметром «Включить события питомцев» для срабатывания идентификаторов питомцев рейда."

L["Enable Mouseover Unit Events"] = "Включить события под курсором"
L["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for the 'mouseover' unit identifier."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.) для идентификатора 'mouseover' (юнит под курсором)."

L["Enable GUID Unit Events"] = "Включить события юнитов по GUID"
L["Whether to fire unit events (UNIT_HEALTH, UNIT_MANA, UNIT_AURA, etc.) using the raw GUID as the unit token, mirroring SuperWoW behavior. Fires for every unit the client tracks — not just named tokens like 'player', 'party1', 'raid1' — which can cause significant event spam in raids, BGs, and crowded zones. Older addons (e.g. pfUI) written for standard named tokens may have performance issues receiving GUID-based events. Addons needing GUID tracking (e.g. Automarker, Cursive) should use the new dedicated UNIT_HEALTH_GUID, UNIT_MANA_GUID, etc. events instead, allowing this to be safely disabled."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_MANA, UNIT_AURA и т. д.), используя необработанный GUID в качестве токена юнита, повторяя поведение SuperWoW. События срабатывают для каждого юнита, отслеживаемого клиентом, — не только для именованных токенов вроде 'player', 'party1', 'raid1', — что может вызывать значительное количество событий в рейдах, на полях боя и в людных зонах. Старые аддоны (например, pfUI), рассчитанные на стандартные именованные токены, могут испытывать проблемы с производительностью при получении событий по GUID. Аддонам, которым нужно отслеживание по GUID (например, Automarker, Cursive), следует использовать новые отдельные события UNIT_HEALTH_GUID, UNIT_MANA_GUID и т. д.; тогда этот параметр можно безопасно отключить."

L["Enable GUID Unit Event Filtering"] = "Включить фильтрацию событий по GUID"
L["When enabled, suppresses high-frequency GUID events that cause spam in older addons — specifically UNIT_AURA, UNIT_HEALTH, UNIT_MANA, and similar events below UNIT_COMBAT, plus UNIT_NAME_UPDATE, UNIT_PORTRAIT_UPDATE, UNIT_INVENTORY_CHANGED, and PLAYER_GUILD_UPDATE. UNIT_COMBAT_GUID and other less frequent GUID events are still fired. Has no effect if Enable GUID Unit Events is disabled. This is a direct replacement for the 'Filter GUID Events' option in PerfBoost."] = "При включении подавляет высокочастотные события по GUID, создающие нагрузку в старых аддонах, — а именно UNIT_AURA, UNIT_HEALTH, UNIT_MANA и аналогичные события ниже UNIT_COMBAT, а также UNIT_NAME_UPDATE, UNIT_PORTRAIT_UPDATE, UNIT_INVENTORY_CHANGED и PLAYER_GUILD_UPDATE. UNIT_COMBAT_GUID и другие редкие события по GUID продолжают срабатывать. Не действует, если параметр «Включить события юнитов по GUID» отключён. Полностью заменяет параметр «Filter GUID Events» в PerfBoost."

L["Preserve Greater Demon Autocast"] = "Сохранять автоприменение больших демонов"
L["Whether to remember and restore Felguard/Doomguard autocast preferences when swapping or resummoning those greater demons."] = "Запоминать и восстанавливать настройки автоприменения стража Скверны и стражника ужаса при смене или повторном призыве этих больших демонов."
