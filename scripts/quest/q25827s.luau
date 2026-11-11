--!strict
-- Pink Power Pact (25827), start script, Eskalade (3000018): job 6512, Battleground Idol and the Green Soul Ring
local angelicBuster = require("lib/angelic_buster")

local eskalade = angelicBuster.eskalade(npc)
local player = angelicBuster.player
local step = angelicBuster.advancements[quest.id]

eskalade:sayNext("You've really been breaking a sweat lately, #h0#.")
eskalade:sayNext("I'm going to be the people's hero, so I have to work extra hard! Angelic Savior, away!", player)
eskalade:sayNext("Ooh, I like hearing that. Which is why I have a little proposition for you...")
eskalade:sayNext("Ugh, I hate it when you talk like that. You sound way too serious.", player)
eskalade:sayNext("I am always serious.")
eskalade:sayNext("That's... honestly a little scary.", player)
eskalade:sayNext("...It's time for a new contract.")
eskalade:sayNext("Another one?!", player)
eskalade:sayNext("Our first pact was decided by fate. This one has to come from your heart. You have to agree to it, freely and sincerely.")
eskalade:sayNext("That sounds weird. Is everything going to get even pinker?", player)
if not eskalade:askYesNo("Most likely, but you'll survive! Now listen closely to my wonderfully attractive voice. Are you ready?") then
	eskalade:sayOk("Take your time. A contract from the heart can't be rushed. Just don't take too long.")
	return
end
if not angelicBuster.advance(eskalade, user, quest, step) then
	return
end
eskalade:sayOk("I'm tougher than ever! Nobody can stop me now!", player)
