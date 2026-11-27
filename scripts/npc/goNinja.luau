--!strict
-- Palanquin (9110107), Mushroom Shrine and Outside Ninja Castle, Npc.wz script goNinja: the ride between the two
local mushroomShrine = 800000000
local outsideNinjaCastle = 800040000

if user.fieldId == outsideNinjaCastle then
	if npc:askYesNo("We are the proud bearers of the palanquin! Shall we carry you back to #b#m800000000##k?") then
		user:warp(mushroomShrine)
	end
	return
end
if npc:askYesNo("We are the proud bearers of the palanquin! Shall we carry you to #b#m800040000##k?") then
	user:warp(outsideNinjaCastle)
end
