--!strict
-- Rien box (1402000), Cold Forest 4 (140090400): the part of A Gift for the Hero (21013) the hero still lacks
local aran = require("lib/aran")

if not aran.isStarted(user, aran.quest.giftForTheHero) then
	return
end
if not user:hasItem(aran.item.pieceOfBamboo) then
	reactor:dropItem(aran.item.pieceOfBamboo)
elseif not user:hasItem(aran.item.wood) then
	reactor:dropItem(aran.item.wood)
end
