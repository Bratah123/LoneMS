--!strict
-- Haystack (1002008), Farm Center (100030300): a Bundle of Hay for A Bite of Hay (22502) drops where it stood
local evan = require("lib/evan")

if evan.isStarted(user, evan.quest.aBiteOfHay) and not user:hasItem(evan.item.bundleOfHay, evan.bundleOfHayCount) then
	reactor:dropItem(evan.item.bundleOfHay)
end
