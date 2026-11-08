--!strict
-- Gaston (1401000) on Lumiere's Waist Deck (150010000): the Phantom's butler, who points to the next vault
local advancement = require("lib/phantom_advancement")
local phantom = require("lib/phantom")

if not phantom.isPhantom(user) then
	npc:sayOk("Welcome aboard Lumiere. The master is not receiving visitors at the moment, but do enjoy the view.")
	return
end
if advancement.gastonGuide(npc, user) then
	return
end
npc:sayOk("Lumiere is ready to fly whenever you are, Master. Do try to bring back something shiny.")
