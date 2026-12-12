-- First file the toc loads: creates the addon table and its strings. The English strings are
-- the keys themselves; a translation replaces them where it has an entry.
Nampower = {}

local TRANSLATIONS = {
	zhCN = {
		["Enable Per Character Settings"] = "启用角色独立设置",
		["Whether to use per character settings for all of the NP_ settings.  This will cause settings saved in your character's NampowerSettings.lua to override any global settings in Config.wtf."] = "是否为所有 NP_ 设置启用角色独立配置。启用后，角色 NampowerSettings.lua 中的设置将覆盖 Config.wtf 中的全局设置。",

		["Queue Cast Time Spells"] = "队列施法时间法术",
		["Whether to enable spell queuing for spells with a cast time"] = "是否对施法时间类法术启用队列功能",

		["Queue Instant Spells"] = "队列瞬发法术",
		["Whether to enable spell queuing for instant cast spells tied to gcd"] = "是否对涉及公共冷却的瞬发法术启用队列功能",

		["Queue On Swing Spells"] = "队列特殊攻击法术",
		["Whether to enable on swing spell queuing"] = "是否对特殊攻击类法术（如战士压制）启用队列功能",

		["Queue Channeling Spells"] = "队列引导法术",
		["Whether to enable channeling spell queuing"] = "是否对引导类法术（如暴风雪）启用队列功能",

		["Queue Targeting Spells"] = "队列目标区域法术",
		["Whether to enable terrain targeting spell queuing"] = "是否对目标区域类法术（如暴风雪）启用队列功能",

		["Queue Spells Coming Off Cooldown"] = "队列冷却结束法术",
		["Whether to enable spell queuing for spells coming off cooldown"] = "是否对即将结束冷却的法术启用队列功能",

		["Queue Windows"] = "队列窗口设置",
		["How much time in ms you have before a cast ends to queue different types of spells"] = "各种法术类型在施法结束前多少毫秒（ms）开始进入队列",

		["Spell Queue Window (ms)"] = "法术队列窗口（ms）",
		["The window in ms before a cast finishes where the next will get queued"] = "当前施法结束前多少毫秒（ms）可将下一个法术加入队列",

		["On Swing Buffer Cooldown (ms)"] = "特殊攻击缓冲冷却（ms）",
		["The cooldown time in ms after an on swing spell before you can queue on swing spells"] = "特殊攻击法术施放后，多少毫秒（ms）内无法再次将同类法术加入队列",

		["Channel Queue Window (ms)"] = "引导法术队列窗口（ms）",
		["The window in ms before a channel finishes where the next will get queued"] = "引导法术结束前多少毫秒（ms）可将下一个法术加入队列",

		["Targeting Queue Window (ms)"] = "目标区域法术队列窗口（ms）",
		["The window in ms before a terrain targeting spell finishes where the next will get queued"] = "目标区域法术结束前多少毫秒（ms）可将下一个法术加入队列",

		["Cooldown Queue Window (ms)"] = "冷却结束队列窗口（ms）",
		["The window in ms before a spell coming off cooldown finishes where the next will get queued"] = "法术冷却结束前多少毫秒（ms）可将该法术加入队列",

		["Cast Options"] = "施法选项",
		["Options for controlling casting behavior"] = "控制施法行为的选项",

		["QOL Options"] = "便利性选项",
		["Quality of life options to prevent common issues"] = "用于防止常见错误的便利性选项",
		["Chat Bubbles"] = "聊天气泡",
		["Chat bubble options"] = "聊天气泡相关选项",
		["Chat Bubbles (Say/Yell)"] = "聊天气泡（说话/大喊）",
		["Whether to enable chat bubbles for /say and /yell messages."] = "是否为 /say 与 /yell 消息启用聊天气泡。",
		["Chat Bubbles (Party)"] = "聊天气泡（队伍）",
		["Whether to enable chat bubbles for /party messages."] = "是否为 /party 消息启用聊天气泡。",
		["Chat Bubbles (Whisper)"] = "聊天气泡（密语）",
		["Whether to enable chat bubbles for /whisper messages."] = "是否为 /whisper 消息启用聊天气泡。",
		["Chat Bubbles (Raid)"] = "聊天气泡（团队）",
		["Whether to enable chat bubbles for /raid messages."] = "是否为 /raid 消息启用聊天气泡。",
		["Chat Bubbles (Battleground)"] = "聊天气泡（战场）",
		["Whether to enable chat bubbles for battleground messages."] = "是否为战场消息启用聊天气泡。",
		["Chat Bubble Distance"] = "聊天气泡距离",
		["The distance in yards to show chat bubbles"] = "显示聊天气泡的最大距离（码）",

		["Advanced options"] = "高级选项",
		["Collection of various advanced options"] = "各类高级选项集合",

		["Double Cast to End Channel Early"] = "双重施法提前结束引导",
		["Whether to allow double casting a spell within 350ms to end channeling on the next tick.  Takes into account your ChannelLatencyReductionPercentage."] = "是否允许350毫秒内双重施法以在下一个伤害周期提前结束引导。受引导延迟削减比例影响。",

		["Quickcast Targeting Spells on Double Cast"] = "双重施法快速施放目标区域法术",
		["Allows casting targeting spells by attempting to cast them twice as opposed to the default client behavior which cancels the targeting indicator"] = "允许通过双次尝试施法来释放目标区域法术，而非默认客户端行为（取消目标指示器）",

		["Interrupt Channels Outside Queue Window"] = "队列窗口外允许打断引导",
		["Whether to allow interrupting channels (the original client behavior) when trying to cast a spell outside the channeling queue window"] = "在引导法术队列窗口外尝试施法时，是否允许打断引导（默认客户端行为）",

		["Retry Server Rejected Spells"] = "重试服务器拒绝的法术",
		["Whether to retry spells that are rejected by the server for these reasons: SPELL_FAILED_ITEM_NOT_READY, SPELL_FAILED_NOT_READY, SPELL_FAILED_SPELL_IN_PROGRESS"] = "是否对因以下原因被服务器拒绝的法术进行重试：未准备就绪、未冷却、已有法术施放中",

		["Quickcast Targeting Spells"] = "快速施放目标区域法术",
		["Whether to enable quick casting for ALL spells with terrain targeting"] = "是否为所有目标区域法术启用快速施放功能",

		["Replace Matching Non GCD Category"] = "替换同类型非公共冷却法术",
		["Whether to replace any queued non gcd spell when a new non gcd spell with the same non zero StartRecoveryCategory is cast.  Most trinkets and spells are category 0 which are ignored by this setting.  The primary use case is to switch which potion you have queued."] = "当施放新的非公共冷却法术且其启动类别相同时，是否替换队列中的同类法术。饰品和多数法术属类别0（不受影响），主要用于替换已队列的药水。",

		["Optimize Buffer Using Packet Timings"] = "基于封包时间优化缓冲",
		["Whether to attempt to optimize your buffer using your latency and server packet timings"] = "是否根据延迟和服务器封包时间优化法术缓冲机制",

		["Minimum Buffer Time (ms)"] = "最低缓冲时间（ms）",
		["The minimum buffer delay in ms added to each cast"] = "为每次施法添加的最小缓冲延迟（毫秒）",

		["Non GCD Buffer Time (ms)"] = "非公共冷却缓冲时间（ms）",
		["The buffer delay in ms added AFTER each cast that is not tied to the gcd"] = "在非公共冷却法术施放后添加的缓冲延迟（毫秒）",

		["Max Buffer Increase (ms)"] = "最大缓冲增加量（ms）",
		["The maximum amount of time in ms to increase the buffer by when the server rejects a cast"] = "当法术被服务器拒绝时，缓冲时间可增加的最大毫秒数",

		["Channel Latency Reduction (%)"] = "引导延迟削减比例（%）",
		["The percentage of your latency to subtract from the end of a channel duration to optimize cast time while hopefully not losing any ticks"] = "为优化施法时间，从引导结束时序中扣除延迟的百分比（避免丢失伤害周期）",

		["Queued Spell Display Options"] = "队列法术显示选项",
		["Options for displaying an icon for the queued spell"] = "队列中法术图标的显示设置",

		["Display queued spell icon"] = "显示队列法术图标",
		["Whether to display an icon of the queued spell"] = "是否显示队列中法术的图标",

		["Icon size"] = "图标尺寸",
		["Change the spell icon size"] = "修改法术图标大小",

		["Allow dragging"] = "允许拖动",
		["Whether to allow interaction with the queued spell icon so you can move it around"] = "是否允许通过拖动交互调整队列法术图标位置",

		["Reset Position"] = "重置位置",
		["Reset the position of the queued spell icon"] = "重置队列法术图标位置",

		["Show/Hide for positioning"] = "显示/隐藏（用于定位）",
		["Test the queued spell icon and position it to your liking"] = "测试队列法术图标位置，按需调整",

		["Prevent Right Click Target Change"] = "阻止右键切换目标",
		["Whether to prevent right-clicking from changing your current target when in combat.  If you don't have a target right click will still change your target even with this on.  This is mainly to prevent accidentally changing targets in combat when trying to adjust your camera."] = "战斗中右键点击是否不改变当前目标（无目标时仍可切换）。主要用于调整镜头时避免误切目标。",

		["Nameplate Distance"] = "姓名板显示距离",
		["The distance in yards to show nameplates"] = "显示姓名板的最大距离（码）",

		["Spam Protection"] = "防连点保护",
		["Whether to enable spam protection functionality that blocks spamming spells while waiting for the server to respond to your initial cast due to issues spamming can cause"] = "是否启用防连点保护功能，避免在等待服务器响应期间连点施法导致的问题",

		["Prevent Right Click PvP Attack"] = "阻止右键PvP攻击",
		["Whether to prevent right-clicking on PvP flagged players to avoid accidental PvP attacks"] = "是否防止右键点击PvP标记玩家以避免误触发PvP攻击",

		["Prevent Mounting When Buff Capped"] = "Buff满时阻止上坐骑",
		["Whether to prevent mounting when you have 32 buffs (buff capped) and are not already mounted. This prevents the issue where you mount but cannot dismount because the mount aura fails to apply due to the buff cap. When blocked, displays an error message."] = "当已有32个增益（Buff已满）且未在坐骑状态时，是否阻止上坐骑，以避免坐骑光环因Buff上限无法施加导致无法下马的问题。被阻止时会显示错误提示。",

		["Enable Enhanced Tooltips"] = "启用增强工具提示",
		["Whether to enable nampower's tooltip additions such as spell proc chance, ICD, and item cooldown text."] = "是否启用 nampower 的工具提示增强内容，例如法术触发几率、内置冷却时间（ICD）和物品冷却文本。",

		["Unit Event Filters"] = "单位事件过滤器",
		["Controls which unit identifiers trigger unit events (UNIT_HEALTH, UNIT_COMBAT, etc.). In the base game the same event can fire multiple times for the same unit, once per identifying string (e.g. 'party1', 'raid1', 'mouseover'). Disabling unused identifiers reduces redundant event calls. Note: 'player', 'target', and 'pet' (your own pet) always trigger regardless of these settings, as they are critical."] = "控制哪些单位标识符触发单位事件（UNIT_HEALTH、UNIT_COMBAT 等）。在原版游戏中，同一单位可能因多个标识符（如 'party1'、'raid1'、'mouseover'）重复触发同一事件。禁用不需要的标识符可减少冗余事件调用。注意：'player'（自身）、'target'（目标）和 'pet'（自己的宠物）始终会触发，不受此处设置影响，因为它们是关键标识符。",

		["Enable Pet Unit Events"] = "启用宠物单位事件",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for party and raid pet identifiers ('party1pet', 'raid1pet', etc.). Party pets additionally require Enable Party Unit Events to be on; raid pets additionally require Enable Raid Unit Events to be on. Your own pet ('pet') always fires events regardless of this setting."] = "是否为队伍和团队宠物标识符（'party1pet'、'raid1pet' 等）触发单位事件（UNIT_HEALTH、UNIT_COMBAT 等）。队伍宠物还需同时开启「启用队伍单位事件」；团队宠物还需同时开启「启用团队单位事件」。自己的宠物（'pet'）始终触发事件，不受此设置影响。",

		["Enable Party Unit Events"] = "启用队伍单位事件",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for party member identifiers ('party1', 'party2', 'party3', 'party4'). Also required alongside Enable Pet Unit Events for party pet identifiers to fire."] = "是否为队伍成员标识符（'party1'、'party2'、'party3'、'party4'）触发单位事件（UNIT_HEALTH、UNIT_COMBAT 等）。同时也是队伍宠物标识符触发的必要条件（需与「启用宠物单位事件」共同开启）。",

		["Enable Raid Unit Events"] = "启用团队单位事件",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for raid member identifiers ('raid1' through 'raid40'). Also required alongside Enable Pet Unit Events for raid pet identifiers to fire."] = "是否为团队成员标识符（'raid1' 至 'raid40'）触发单位事件（UNIT_HEALTH、UNIT_COMBAT 等）。同时也是团队宠物标识符触发的必要条件（需与「启用宠物单位事件」共同开启）。",

		["Enable Mouseover Unit Events"] = "启用鼠标悬停单位事件",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for the 'mouseover' unit identifier."] = "是否为 'mouseover'（鼠标悬停）单位标识符触发单位事件（UNIT_HEALTH、UNIT_COMBAT 等）。",

		["Enable GUID Unit Events"] = "启用GUID单位事件",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_MANA, UNIT_AURA, etc.) using the raw GUID as the unit token, mirroring SuperWoW behavior. Fires for every unit the client tracks — not just named tokens like 'player', 'party1', 'raid1' — which can cause significant event spam in raids, BGs, and crowded zones. Older addons (e.g. pfUI) written for standard named tokens may have performance issues receiving GUID-based events. Addons needing GUID tracking (e.g. Automarker, Cursive) should use the new dedicated UNIT_HEALTH_GUID, UNIT_MANA_GUID, etc. events instead, allowing this to be safely disabled."] = "是否使用原始 GUID 作为单位标识符触发单位事件（UNIT_HEALTH、UNIT_MANA、UNIT_AURA 等），模拟 SuperWoW 行为。此功能会对客户端跟踪的所有单位触发事件——不仅限于 'player'、'party1'、'raid1' 等命名标识符——在团队、战场和人口密集区域可能产生大量事件。为标准命名标识符设计的旧版插件（如 pfUI）在收到 GUID 事件时可能出现性能问题。需要 GUID 跟踪的插件（如 Automarker、Cursive）应改用专用的 UNIT_HEALTH_GUID、UNIT_MANA_GUID 等事件，届时可安全禁用此选项。",

		["Enable GUID Unit Event Filtering"] = "启用GUID单位事件过滤",
		["When enabled, suppresses high-frequency GUID events that cause spam in older addons — specifically UNIT_AURA, UNIT_HEALTH, UNIT_MANA, and similar events below UNIT_COMBAT, plus UNIT_NAME_UPDATE, UNIT_PORTRAIT_UPDATE, UNIT_INVENTORY_CHANGED, and PLAYER_GUILD_UPDATE. UNIT_COMBAT_GUID and other less frequent GUID events are still fired. Has no effect if Enable GUID Unit Events is disabled. This is a direct replacement for the 'Filter GUID Events' option in PerfBoost."] = "启用后，将屏蔽对旧版插件造成刷屏的高频 GUID 事件——具体包括 UNIT_COMBAT 以下的事件（如 UNIT_AURA、UNIT_HEALTH、UNIT_MANA 等），以及 UNIT_NAME_UPDATE、UNIT_PORTRAIT_UPDATE、UNIT_INVENTORY_CHANGED 和 PLAYER_GUILD_UPDATE。UNIT_COMBAT_GUID 及其他低频 GUID 事件仍会正常触发。若已禁用「启用GUID单位事件」，则此设置无效。此选项直接替代 PerfBoost 中的「过滤GUID事件」功能。",

		["Preserve Greater Demon Autocast"] = "保留大型恶魔自动施法",
		["Whether to remember and restore Felguard/Doomguard autocast preferences when swapping or resummoning those greater demons."] = "切换或重新召唤地狱守卫/末日守卫时，是否记忆并恢复其自动施法设置。",
	},
	ruRU = {
		["Enable Per Character Settings"] = "Включить настройки для каждого персонажа",
		["Whether to use per character settings for all of the NP_ settings.  This will cause settings saved in your character's NampowerSettings.lua to override any global settings in Config.wtf."] = "Использовать отдельные настройки для каждого персонажа для всех параметров NP_. Настройки, сохранённые в файле NampowerSettings.lua персонажа, будут переопределять глобальные настройки из Config.wtf.",

		["Queue Cast Time Spells"] = "Очередь заклинаний со временем чтения",
		["Whether to enable spell queuing for spells with a cast time"] = "Включить постановку в очередь заклинаний со временем чтения",

		["Queue Instant Spells"] = "Очередь мгновенных заклинаний",
		["Whether to enable spell queuing for instant cast spells tied to gcd"] = "Включить постановку в очередь мгновенных заклинаний, связанных с ГКД",

		["Queue On Swing Spells"] = "Очередь заклинаний при ударе",
		["Whether to enable on swing spell queuing"] = "Включить постановку в очередь заклинаний, применяемых при следующем ударе",

		["Queue Channeling Spells"] = "Очередь заклинаний с поддержанием",
		["Whether to enable channeling spell queuing"] = "Включить постановку в очередь заклинаний с поддержанием",

		["Queue Targeting Spells"] = "Очередь заклинаний по области",
		["Whether to enable terrain targeting spell queuing"] = "Включить постановку в очередь заклинаний, применяемых по области",

		["Queue Spells Coming Off Cooldown"] = "Очередь заклинаний после восстановления",
		["Whether to enable spell queuing for spells coming off cooldown"] = "Включить постановку в очередь заклинаний, у которых заканчивается время восстановления",

		["Queue Windows"] = "Окна очереди",
		["How much time in ms you have before a cast ends to queue different types of spells"] = "Сколько миллисекунд (мс) до окончания применения отводится на постановку в очередь различных типов заклинаний",

		["Spell Queue Window (ms)"] = "Окно очереди заклинаний (мс)",
		["The window in ms before a cast finishes where the next will get queued"] = "Окно в миллисекундах до окончания применения, в котором следующее заклинание будет поставлено в очередь",

		["On Swing Buffer Cooldown (ms)"] = "Время восстановления буфера удара (мс)",
		["The cooldown time in ms after an on swing spell before you can queue on swing spells"] = "Время в миллисекундах после заклинания, применяемого при ударе, в течение которого нельзя поставить в очередь следующее такое заклинание",

		["Channel Queue Window (ms)"] = "Окно очереди поддержания (мс)",
		["The window in ms before a channel finishes where the next will get queued"] = "Сколько миллисекунд до окончания поддержания отводится на постановку следующего заклинания в очередь",

		["Targeting Queue Window (ms)"] = "Окно очереди заклинаний по области (мс)",
		["The window in ms before a terrain targeting spell finishes where the next will get queued"] = "Окно в миллисекундах до окончания заклинания по области, в котором следующее заклинание будет поставлено в очередь",

		["Cooldown Queue Window (ms)"] = "Окно очереди после восстановления (мс)",
		["The window in ms before a spell coming off cooldown finishes where the next will get queued"] = "Окно в миллисекундах до окончания времени восстановления заклинания, в котором оно будет поставлено в очередь",

		["Cast Options"] = "Параметры применения",
		["Options for controlling casting behavior"] = "Параметры, управляющие поведением при применении заклинаний",

		["QOL Options"] = "Параметры удобства",
		["Quality of life options to prevent common issues"] = "Параметры удобства для предотвращения типичных проблем",
		["Chat Bubbles"] = "Речевые пузыри",
		["Chat bubble options"] = "Параметры речевых пузырей",
		["Chat Bubbles (Say/Yell)"] = "Речевые пузыри (сказать/крик)",
		["Whether to enable chat bubbles for /say and /yell messages."] = "Включить речевые пузыри для сообщений /say и /yell.",
		["Chat Bubbles (Party)"] = "Речевые пузыри (группа)",
		["Whether to enable chat bubbles for /party messages."] = "Включить речевые пузыри для сообщений /party.",
		["Chat Bubbles (Whisper)"] = "Речевые пузыри (шёпот)",
		["Whether to enable chat bubbles for /whisper messages."] = "Включить речевые пузыри для сообщений /whisper.",
		["Chat Bubbles (Raid)"] = "Речевые пузыри (рейд)",
		["Whether to enable chat bubbles for /raid messages."] = "Включить речевые пузыри для сообщений /raid.",
		["Chat Bubbles (Battleground)"] = "Речевые пузыри (поле боя)",
		["Whether to enable chat bubbles for battleground messages."] = "Включить речевые пузыри для сообщений на поле боя.",
		["Chat Bubble Distance"] = "Дальность речевых пузырей",
		["The distance in yards to show chat bubbles"] = "Расстояние в ярдах, на котором отображаются речевые пузыри",

		["Advanced options"] = "Дополнительные параметры",
		["Collection of various advanced options"] = "Набор различных дополнительных параметров",

		["Double Cast to End Channel Early"] = "Двойное нажатие для досрочного завершения поддержания",
		["Whether to allow double casting a spell within 350ms to end channeling on the next tick.  Takes into account your ChannelLatencyReductionPercentage."] = "Позволяет дважды применить заклинание в течение 350 мс, чтобы завершить поддержание на следующем такте. Учитывает параметр ChannelLatencyReductionPercentage.",

		["Quickcast Targeting Spells on Double Cast"] = "Быстрое применение заклинаний по области двойным нажатием",
		["Allows casting targeting spells by attempting to cast them twice as opposed to the default client behavior which cancels the targeting indicator"] = "Позволяет применять заклинания по области повторной попыткой применения вместо стандартного поведения клиента, отменяющего указатель цели",

		["Interrupt Channels Outside Queue Window"] = "Разрешить прерывать поддержание вне окна очереди",
		["Whether to allow interrupting channels (the original client behavior) when trying to cast a spell outside the channeling queue window"] = "Разрешить прерывать поддержание (стандартное поведение клиента) при попытке применить заклинание вне окна очереди заклинаний с поддержанием",

		["Retry Server Rejected Spells"] = "Повторять отклонённые сервером заклинания",
		["Whether to retry spells that are rejected by the server for these reasons: SPELL_FAILED_ITEM_NOT_READY, SPELL_FAILED_NOT_READY, SPELL_FAILED_SPELL_IN_PROGRESS"] = "Повторять заклинания, отклонённые сервером по причинам SPELL_FAILED_ITEM_NOT_READY, SPELL_FAILED_NOT_READY и SPELL_FAILED_SPELL_IN_PROGRESS",

		["Quickcast Targeting Spells"] = "Быстрое применение заклинаний по области",
		["Whether to enable quick casting for ALL spells with terrain targeting"] = "Включить быстрое применение для ВСЕХ заклинаний, применяемых по области",

		["Replace Matching Non GCD Category"] = "Заменять заклинания той же категории вне ГКД",
		["Whether to replace any queued non gcd spell when a new non gcd spell with the same non zero StartRecoveryCategory is cast.  Most trinkets and spells are category 0 which are ignored by this setting.  The primary use case is to switch which potion you have queued."] = "Заменять заклинание в очереди, не связанное с ГКД, если применяется новое такое заклинание с той же ненулевой категорией восстановления (StartRecoveryCategory). Большинство аксессуаров и заклинаний относятся к категории 0 и не затрагиваются этим параметром. Основное применение — смена зелья, поставленного в очередь.",

		["Optimize Buffer Using Packet Timings"] = "Оптимизировать буфер по времени пакетов",
		["Whether to attempt to optimize your buffer using your latency and server packet timings"] = "Пытаться оптимизировать буфер с учётом задержки и времени пакетов сервера",

		["Minimum Buffer Time (ms)"] = "Минимальное время буфера (мс)",
		["The minimum buffer delay in ms added to each cast"] = "Минимальная задержка буфера в миллисекундах, добавляемая к каждому применению",

		["Non GCD Buffer Time (ms)"] = "Время буфера вне ГКД (мс)",
		["The buffer delay in ms added AFTER each cast that is not tied to the gcd"] = "Задержка буфера в миллисекундах, добавляемая ПОСЛЕ каждого применения, не связанного с ГКД",

		["Max Buffer Increase (ms)"] = "Максимальное увеличение буфера (мс)",
		["The maximum amount of time in ms to increase the buffer by when the server rejects a cast"] = "Максимальное время в миллисекундах, на которое может увеличиваться буфер при отклонении применения сервером",

		["Channel Latency Reduction (%)"] = "Сокращение задержки поддержания (%)",
		["The percentage of your latency to subtract from the end of a channel duration to optimize cast time while hopefully not losing any ticks"] = "Процент задержки, вычитаемый из конца длительности поддержания, чтобы сократить время применения, по возможности не теряя тактов",

		["Queued Spell Display Options"] = "Отображение заклинания в очереди",
		["Options for displaying an icon for the queued spell"] = "Параметры отображения значка заклинания, поставленного в очередь",

		["Display queued spell icon"] = "Показывать значок заклинания в очереди",
		["Whether to display an icon of the queued spell"] = "Отображать значок заклинания, поставленного в очередь",

		["Icon size"] = "Размер значка",
		["Change the spell icon size"] = "Изменение размера значка заклинания",

		["Allow dragging"] = "Разрешить перетаскивание",
		["Whether to allow interaction with the queued spell icon so you can move it around"] = "Разрешить взаимодействие со значком заклинания в очереди, чтобы его можно было перемещать",

		["Reset Position"] = "Сбросить положение",
		["Reset the position of the queued spell icon"] = "Сбросить положение значка заклинания в очереди",

		["Show/Hide for positioning"] = "Показать/скрыть для настройки",
		["Test the queued spell icon and position it to your liking"] = "Показать значок заклинания в очереди и разместить его по своему вкусу",

		["Prevent Right Click Target Change"] = "Запретить смену цели правой кнопкой",
		["Whether to prevent right-clicking from changing your current target when in combat.  If you don't have a target right click will still change your target even with this on.  This is mainly to prevent accidentally changing targets in combat when trying to adjust your camera."] = "Запретить правой кнопке менять текущую цель в бою. При отсутствии цели правая кнопка всё равно сменит её, даже если параметр включён. В основном предотвращает случайную смену цели в бою при настройке камеры.",

		["Nameplate Distance"] = "Дальность табличек с именами",
		["The distance in yards to show nameplates"] = "Расстояние в ярдах, на котором отображаются таблички с именами",

		["Spam Protection"] = "Защита от спама",
		["Whether to enable spam protection functionality that blocks spamming spells while waiting for the server to respond to your initial cast due to issues spamming can cause"] = "Включить защиту от спама, которая блокирует многократное применение заклинаний в ожидании ответа сервера на первоначальное применение, чтобы избежать проблем, вызываемых спамом",

		["Prevent Right Click PvP Attack"] = "Запретить PvP-атаку правой кнопкой",
		["Whether to prevent right-clicking on PvP flagged players to avoid accidental PvP attacks"] = "Запретить правый клик по игрокам с PvP-флагом, чтобы избежать случайных PvP-атак",

		["Prevent Mounting When Buff Capped"] = "Запретить посадку верхом при лимите эффектов",
		["Whether to prevent mounting when you have 32 buffs (buff capped) and are not already mounted. This prevents the issue where you mount but cannot dismount because the mount aura fails to apply due to the buff cap. When blocked, displays an error message."] = "Запретить садиться верхом, когда у вас 32 положительных эффекта (достигнут лимит) и вы ещё не верхом. Это предотвращает ситуацию, когда сесть верхом можно, а слезть нельзя, так как аура средства передвижения не применяется из-за лимита эффектов. При блокировке показывается сообщение об ошибке.",

		["Enable Enhanced Tooltips"] = "Включить улучшенные подсказки",
		["Whether to enable nampower's tooltip additions such as spell proc chance, ICD, and item cooldown text."] = "Включить дополнения nampower в подсказках: шанс срабатывания заклинания, внутреннее время восстановления (ICD) и текст времени восстановления предметов.",

		["Unit Event Filters"] = "Фильтры событий юнитов",
		["Controls which unit identifiers trigger unit events (UNIT_HEALTH, UNIT_COMBAT, etc.). In the base game the same event can fire multiple times for the same unit, once per identifying string (e.g. 'party1', 'raid1', 'mouseover'). Disabling unused identifiers reduces redundant event calls. Note: 'player', 'target', and 'pet' (your own pet) always trigger regardless of these settings, as they are critical."] = "Определяет, какие идентификаторы юнитов вызывают события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.). В базовой игре одно и то же событие может срабатывать для одного юнита несколько раз — по разу на каждую строку-идентификатор (например, 'party1', 'raid1', 'mouseover'). Отключение неиспользуемых идентификаторов сокращает количество лишних вызовов событий. Примечание: 'player', 'target' и 'pet' (ваш питомец) срабатывают всегда независимо от этих параметров, так как являются критически важными.",

		["Enable Pet Unit Events"] = "Включить события питомцев",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for party and raid pet identifiers ('party1pet', 'raid1pet', etc.). Party pets additionally require Enable Party Unit Events to be on; raid pets additionally require Enable Raid Unit Events to be on. Your own pet ('pet') always fires events regardless of this setting."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.) для идентификаторов питомцев группы и рейда ('party1pet', 'raid1pet' и т. д.). Для питомцев группы также должен быть включён параметр «Включить события группы», для питомцев рейда — «Включить события рейда». Ваш питомец ('pet') вызывает события всегда независимо от этого параметра.",

		["Enable Party Unit Events"] = "Включить события группы",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for party member identifiers ('party1', 'party2', 'party3', 'party4'). Also required alongside Enable Pet Unit Events for party pet identifiers to fire."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.) для идентификаторов участников группы ('party1', 'party2', 'party3', 'party4'). Также требуется вместе с параметром «Включить события питомцев» для срабатывания идентификаторов питомцев группы.",

		["Enable Raid Unit Events"] = "Включить события рейда",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for raid member identifiers ('raid1' through 'raid40'). Also required alongside Enable Pet Unit Events for raid pet identifiers to fire."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.) для идентификаторов участников рейда ('raid1'–'raid40'). Также требуется вместе с параметром «Включить события питомцев» для срабатывания идентификаторов питомцев рейда.",

		["Enable Mouseover Unit Events"] = "Включить события под курсором",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for the 'mouseover' unit identifier."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_COMBAT и т. д.) для идентификатора 'mouseover' (юнит под курсором).",

		["Enable GUID Unit Events"] = "Включить события юнитов по GUID",
		["Whether to fire unit events (UNIT_HEALTH, UNIT_MANA, UNIT_AURA, etc.) using the raw GUID as the unit token, mirroring SuperWoW behavior. Fires for every unit the client tracks — not just named tokens like 'player', 'party1', 'raid1' — which can cause significant event spam in raids, BGs, and crowded zones. Older addons (e.g. pfUI) written for standard named tokens may have performance issues receiving GUID-based events. Addons needing GUID tracking (e.g. Automarker, Cursive) should use the new dedicated UNIT_HEALTH_GUID, UNIT_MANA_GUID, etc. events instead, allowing this to be safely disabled."] = "Вызывать события юнитов (UNIT_HEALTH, UNIT_MANA, UNIT_AURA и т. д.), используя необработанный GUID в качестве токена юнита, повторяя поведение SuperWoW. События срабатывают для каждого юнита, отслеживаемого клиентом, — не только для именованных токенов вроде 'player', 'party1', 'raid1', — что может вызывать значительное количество событий в рейдах, на полях боя и в людных зонах. Старые аддоны (например, pfUI), рассчитанные на стандартные именованные токены, могут испытывать проблемы с производительностью при получении событий по GUID. Аддонам, которым нужно отслеживание по GUID (например, Automarker, Cursive), следует использовать новые отдельные события UNIT_HEALTH_GUID, UNIT_MANA_GUID и т. д.; тогда этот параметр можно безопасно отключить.",

		["Enable GUID Unit Event Filtering"] = "Включить фильтрацию событий по GUID",
		["When enabled, suppresses high-frequency GUID events that cause spam in older addons — specifically UNIT_AURA, UNIT_HEALTH, UNIT_MANA, and similar events below UNIT_COMBAT, plus UNIT_NAME_UPDATE, UNIT_PORTRAIT_UPDATE, UNIT_INVENTORY_CHANGED, and PLAYER_GUILD_UPDATE. UNIT_COMBAT_GUID and other less frequent GUID events are still fired. Has no effect if Enable GUID Unit Events is disabled. This is a direct replacement for the 'Filter GUID Events' option in PerfBoost."] = "При включении подавляет высокочастотные события по GUID, создающие нагрузку в старых аддонах, — а именно UNIT_AURA, UNIT_HEALTH, UNIT_MANA и аналогичные события ниже UNIT_COMBAT, а также UNIT_NAME_UPDATE, UNIT_PORTRAIT_UPDATE, UNIT_INVENTORY_CHANGED и PLAYER_GUILD_UPDATE. UNIT_COMBAT_GUID и другие редкие события по GUID продолжают срабатывать. Не действует, если параметр «Включить события юнитов по GUID» отключён. Полностью заменяет параметр «Filter GUID Events» в PerfBoost.",

		["Preserve Greater Demon Autocast"] = "Сохранять автоприменение больших демонов",
		["Whether to remember and restore Felguard/Doomguard autocast preferences when swapping or resummoning those greater demons."] = "Запоминать и восстанавливать настройки автоприменения стража Скверны и стражника ужаса при смене или повторном призыве этих больших демонов.",
	},
}

local translation = TRANSLATIONS[GetLocale()] or {}
Nampower.L = setmetatable({}, {
	__index = function(_, key)
		return translation[key] or key
	end,
})
