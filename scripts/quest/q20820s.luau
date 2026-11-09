--!strict
-- The City of Ereve (20820) start, Kimu (1102101) in Forest of Beginning 1 (130030000): the welcome, then the Orientation
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("Welcome to Ereve! This is the safest and most peaceful place in all of Maple World. Empress Cygnus keeps it nice all the time!\r\nYou're #b#h0##k, right? Here to join the Cygnus Knights. I'm your guide, #p1102101#. All the Noblesses in town come to me first!")
npc:sayNext("You need to get over to the Knight's Orientation right away. They're getting started already. Follow me, okay?")
if not tutorial.pass(quest) then
	return
end
user:warp(tutorial.field.knightOrientation, 0)
