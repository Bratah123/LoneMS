--!strict
-- Waist Deck (915000100): the Phantom goes over the plan, then Gaston (1402000) offers A Proper Introduction (25000)
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isNewPhantom(user) then
	return
end
phantom.enterSolo(user, field.id, phantom.event.tutorial)
phantom.setStage(user, field.id)
if user:questState(phantom.quest.properIntroduction) ~= phantom.kNotStarted then
	return
end
phantom.sceneOnce(user, "waistDeck", {
	me("The whole of Maple World's high society, gathered in one room, waiting for a show. They're about to get one."),
	me("Gaston should have the final preparations ready. I'd better hear him out before I make my entrance."),
})
user:openNpc(phantom.npc.gastonAirship)
