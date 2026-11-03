--!strict
-- Toh Relicseeker (9201117), the free stylist in the Free Market Entrance
local styles = require("lib/toh_styles")

local kHairColors = 8
local kEyeColors = 9

local choice = npc:askMenu("Hi, I am the Universal Stylist. What would you like to do?", {
	"I would like to change my hair (Hair 1).",
	"I would like to change my hair (Hair 2).",
	"I would like to change my hair (Hair 3).",
	"I would like to change my hair (Hair 4).",
	"I would like to change my eyes (Eyes 1).",
	"I would like to change my eyes (Eyes 2).",
	"I would like to change my hair color.",
	"I would like to change my eye color.",
	"I would like to change my skin color.",
})

local female = user.gender == 1
local candidates: { number } = {}
local text: string

if choice <= 3 then
	local page = (if female then styles.femaleHair else styles.maleHair)[choice + 1]
	local color = user.hair % 10
	for _, style in page do
		table.insert(candidates, style + color)
	end
	text = "Choose your new hairstyle!"
elseif choice <= 5 then
	candidates = table.clone((if female then styles.femaleFace else styles.maleFace)[choice - 3])
	text = "Choose your new eyes!"
elseif choice == 6 then
	local style = user.hair - user.hair % 10
	for color = 0, kHairColors - 1 do
		table.insert(candidates, style + color)
	end
	text = "Choose your new hair color!"
elseif choice == 7 then
	local face = user.face - (user.face // 100 % 10) * 100
	for color = 0, kEyeColors - 1 do
		table.insert(candidates, face + color * 100)
	end
	text = "Choose your new eye color!"
else
	candidates = table.clone(styles.skins)
	text = "Choose your new skin color!"
end

candidates = user:validLooks(candidates)
if #candidates == 0 then
	npc:sayOk("I have nothing to offer you there, sorry.")
	return
end

local chosen = npc:askAvatar(text, candidates)
local changed
if choice <= 3 or choice == 6 then
	changed = user:setHair(chosen)
elseif choice <= 5 or choice == 7 then
	changed = user:setFace(chosen)
else
	changed = user:setSkin(chosen)
end

if not changed then
	npc:sayOk("That is the look you already have, so nothing changed.")
end
