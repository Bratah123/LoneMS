--!strict
-- Regular Cab in Victoria (1012000). Free until mesos can be charged.

local kTowns = {
	104000000, -- Lith Harbor
	100000000, -- Henesys
	103000000, -- Kerning City
	101000000, -- Ellinia
	102000000, -- Perion
	120000100, -- Nautilus
	105000000, -- Sleepywood
}

local function isOnVictoria(fieldId: number): boolean
	return fieldId // 100000000 == 1
end

if not isOnVictoria(user.fieldId) then
	npc:sayOk("I only drive around #bVictoria Island#k. Find me there!")
	return
end

local destinations: { number } = {}
local choices: { string } = {}
for _, town in kTowns do
	if town ~= user.fieldId then
		table.insert(destinations, town)
		table.insert(choices, `#m{town}#`)
	end
end

npc:sayNext("Hello, I drive the #bRegular Cab#k. If you want to go from town to town safely and fast, then ride our cab.")
local choice = npc:askMenu("Where would you like to go?", choices)
local destination = destinations[choice + 1]

if npc:askYesNo(`So you want to go to #b#m{destination}##k?`) then
	user:warp(destination)
else
	npc:sayOk("Come back any time you need a ride.")
end
