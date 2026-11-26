--!strict
-- Crimson Sky Nest (240080500), portals boss00-boss13: the first touch calls the Dragon Rider, the event keeps it once
local run = user.partyQuest
if run ~= nil then
	run:signal("summon")
end
