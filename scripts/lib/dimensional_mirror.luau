--!strict
-- The Dimensional Mirror (9010022, the Quick Move "Dimensional Portal"): its slide menu, the warps and the way back
local mirror = {}

-- game::field::kSharedInstance, the instance id of a field nobody owns
local kSharedInstance = 0

-- CScriptMan::OnAskSlideMenu 0xC4AF00 type 0 opens CSlideMenuDlgEX on UIWindow2.img/SlideMenu/0
local kDimensionalGate = 0
-- CSlideMenuDlgEX::SetSlideMenuDlg 0xCEB740 reads it into +196, which no v162 code uses
local kUnusedSlideDefault = 0

-- Map.wz returnMap / forcedReturn "none"
local kNoField = 999999999
local kFallbackField = 100000000
local kQuestNotStarted = 0

-- In no Quest.wz table or script, holds the field the mirror was used in and the hub it led to
local kReturnQuest = 7084
local kFieldKey = "field"
local kHubKey = "hub"

-- Every field whose exit script leads back through the record, by hub
local hubs: { [string]: { fields: { number }, fallback: number? } } = {
	ariant = { fields = { 980010000, 980020000 }, fallback = 260000000 },
	dojo = { fields = { 925020000, 925020001 }, fallback = 250000000 },
	gonzo = { fields = { 956000000, 956000100 } },
	carnival = { fields = { 980000000, 980030000 } },
	seaOfFog = { fields = { 923020000 } },
	pyramid = { fields = { 926010000 } },
	guestHouse = { fields = { 910002000, 910002010, 910002020 } },
	alliance = { fields = { 913050010, 913051007, 913051100, 913051102 } },
	azwan = { fields = { 262010000, 262000000 } },
	goldenTemple = { fields = { 252000000 } },
	evolution = { fields = { 957000000 } },
	invasion = { fields = { 940020000 } },
	crimsonwood = { fields = { 610030010 } },
	athenaeum = { fields = { 302000000 } },
	rootAbyss = { fields = { 105200000 } },
	seed = { fields = { 992000000 } },
	alienVisitors = { fields = { 861000000 } },
	tynerum = { fields = { 863010000 } },
	crimsonSky = { fields = { 240080000 }, fallback = 240030102 },
}

type Destination = {
	-- UI/UIWindow2.img/SlideMenu/0/BtMain/<button>, PQuest.img info/buttonCode
	button: number,
	field: number,
	hub: string,
	-- The QuestInfo guide naming a button with no PQuest.img buttonCode
	guide: number?,
	-- The party quest event whose QR dailyChallenge the hover tooltip reads
	event: string?,
	-- A quest that must be started or completed before the button shows
	quest: number?,
	-- Shown in place of the guide or field name
	name: string?,
}

-- The buttons whose QuestInfo guide routes through the Dimensional Mirror
local destinations: { Destination } = {
	{ button = 0, field = 980010000, hub = "ariant", guide = 1329 },
	{ button = 1, field = 925020000, hub = "dojo" },
	{ button = 2, field = 956000000, hub = "gonzo" },
	{ button = 3, field = 980030000, hub = "carnival", guide = 1302 },
	{ button = 4, field = 923020000, hub = "seaOfFog" },
	{ button = 5, field = 926010000, hub = "pyramid" },
	{ button = 17, field = 240080000, hub = "crimsonSky", event = "dragon_rider" },
	{ button = 25, field = 913050010, hub = "alliance" },
	{ button = 27, field = 262010000, hub = "azwan", guide = 1342 },
	{ button = 28, field = 252000000, hub = "goldenTemple", guide = 1338 },
	{ button = 32, field = 957000000, hub = "evolution", event = "evolving_system" },
	{ button = 33, field = 940020000, hub = "invasion", event = "dimension_invasion" },
	{ button = 35, field = 910002010, hub = "guestHouse" },
	-- v162's Tangyoon's Kitchen 912080000 holds no NPC; Tangyoon 1097000 stands in the Guest House
	{ button = 37, field = 910002000, hub = "guestHouse", event = "tangyoon" },
	{ button = 38, field = 610030010, hub = "crimsonwood" },
	{ button = 39, field = 302000000, hub = "athenaeum" },
	{ button = 40, field = 910002000, hub = "guestHouse" },
	{ button = 42, field = 105200000, hub = "rootAbyss" },
	{ button = 43, field = 992000000, hub = "seed", name = "Tower of Oz" },
	{ button = 200, field = 861000000, hub = "alienVisitors", event = "alien_visitors" },
	{ button = 201, field = 863010000, hub = "tynerum", name = "Gollux" },
}

-- The client ends a name at the next '#', and a list ending in '#' overruns it
local kUnnamedButton = "Dimensional Gate"
-- QuestInfo names open with a category tag such as "[Battle Content] "
local kQuestTagPattern = "^%[[^%]]*%]%s*"

local function hubOf(fieldId: number): string?
	for key, hub in hubs do
		if table.find(hub.fields, fieldId) ~= nil then
			return key
		end
	end
	return nil
end

local function isHubField(fieldId: number): boolean
	return hubOf(fieldId) ~= nil
end

local function isField(fieldId: number?): boolean
	return fieldId ~= nil and fieldId > 0 and fieldId == math.floor(fieldId) and fieldId ~= kNoField
end

-- A hub left by its exit: its home town, else its Map.wz returnMap, else Henesys
local function hubFallback(user: User, hubKey: string): number
	local hub = hubs[hubKey]
	if hub ~= nil and hub.fallback ~= nil then
		return hub.fallback
	end
	local fallback = user.field.returnMap
	if isField(fallback) and fallback ~= user.fieldId and not isHubField(fallback) then
		return fallback
	end
	return kFallbackField
end

local function isOpen(user: User, destination: Destination): boolean
	if destination.quest ~= nil and user:questState(destination.quest) == kQuestNotStarted then
		return false
	end
	local info = partyQuestByButton(destination.button)
	if info == nil then
		return true
	end
	return user.level >= info.levelMin and (info.levelMax == 0 or user.level <= info.levelMax)
end

local function nameOf(user: User, destination: Destination): string
	if destination.name ~= nil then
		return destination.name
	end
	local info = partyQuestByButton(destination.button)
	local guide = destination.guide or (if info ~= nil then info.questId else nil)
	local name = if guide ~= nil then user:quest(guide).name else ""
	if name == "" or string.find(name, "#", 1, true) ~= nil then
		name = fieldName(destination.field)
	end
	name = string.gsub(name, "#", "")
	name = string.gsub(name, kQuestTagPattern, "")
	name = string.gsub(name, "%s+$", "")
	if name == "" then
		return kUnnamedButton
	end
	return name
end

-- Kept while the user moves between hubs through the mirror, reset in any other field
local function originField(user: User): number
	local current = hubOf(user.fieldId)
	if current == nil then
		return user.fieldId
	end
	local record = user:quest(kReturnQuest)
	local stored = tonumber(record:getEx(kFieldKey))
	if record:getEx(kHubKey) == current and isField(stored) and not isHubField(stored :: number) then
		return stored :: number
	end
	return hubFallback(user, current)
end

-- unityPortal: the slide menu of every destination the user's level opens
function mirror.open(npc: Npc, user: User)
	if user.instanceId ~= kSharedInstance then
		npc:sayOk("The #bDimensional Mirror#k shows nothing but your own reflection here.")
		return
	end
	local entries: { string } = {}
	local offered: { number } = {}
	for _, destination in destinations do
		if destination.event ~= nil then
			user:partyQuestCount(destination.event)
		end
		if isOpen(user, destination) then
			table.insert(entries, `#{destination.button}#{nameOf(user, destination)}`)
			table.insert(offered, destination.button)
		end
	end
	if #offered == 0 then
		npc:sayOk("The #bDimensional Mirror#k shows nothing you can reach yet.")
		return
	end
	local button = npc:askSlideMenu(kDimensionalGate, kUnusedSlideDefault, table.concat(entries), offered)
	for _, destination in destinations do
		if destination.button == button then
			if not isOpen(user, destination) then
				return
			end
			mirror.enter(user, destination.hub, destination.field)
			return
		end
	end
end

-- Records the way back for the hub's exit, then warps into the hub
function mirror.enter(user: User, hubKey: string, field: number)
	local record = user:quest(kReturnQuest)
	record:setEx(kFieldKey, tostring(originField(user)))
	record:setEx(kHubKey, hubKey)
	user:warp(field)
end

-- The field to return to from a hub: the recorded one when this hub wrote it, else the fallback
local function returnField(user: User, hubKey: string, legacy: number?): number
	local record = user:quest(kReturnQuest)
	local stored = tonumber(record:getEx(kFieldKey))
	local matches = record:getEx(kHubKey) == hubKey
	record:setEx(kHubKey, "")
	if matches and isField(stored) and not isHubField(stored :: number) then
		return stored :: number
	end
	if legacy ~= nil then
		return legacy
	end
	return hubFallback(user, hubKey)
end

-- Whether the mirror brought the user to this hub and the way back is recorded
function mirror.cameThrough(user: User, hubKey: string): boolean
	return user:quest(kReturnQuest):getEx(kHubKey) == hubKey
end

-- A hub's exit: back to where the mirror was used, else the hub's fallback field
function mirror.leave(user: User, hubKey: string, legacy: number?)
	user:warp(returnField(user, hubKey, legacy))
end

return mirror
