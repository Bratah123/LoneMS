--!strict
-- Han the Broker (2111007), Magatia (261000000): the Jett Secret Alchemy Request 53242-53244 without the bulb
local jett = require("lib/jett")

local greeting = "Hm... Don't doubt me just because I'm a back street broker. I deal in trust... And I keep up my credit."

local function secretTrade(quest: Quest): boolean
	if quest.state == jett.kNotStarted then
		if not quest:canStart() then
			return false
		end
		jett.offerSecretTrade(npc, user, quest)
		return true
	end
	if quest.state ~= jett.kStarted then
		return false
	end
	if not quest:canComplete() then
		npc:sayOk(`#b#t{jett.item.bubblingDoll}##k, #b#t{jett.item.cheapPart}##k, and #b#t{jett.item.brokenPart}##k can be obtained from #r#o4110300##k, #r#o4110301##k, and #r#o5110301##k, respectively.`)
		return true
	end
	npc:sayNext("You got them without being seen, right? Then I can begin work on the Matter Disassembler at once.")
	if quest:complete() then
		npc:sayOk("Your discretion is most appreciated. I will send these to my associate...")
	end
	return true
end

local function assembly(quest: Quest): boolean
	if quest.state == jett.kStarted then
		npc:sayOk(`Take these materials and get back to him quickly. #p{jett.npc.bedin}# is in the #b#m{jett.field.alcadnoSociety}##k.`)
		return true
	end
	if quest.state ~= jett.kNotStarted or not quest:canStart() then
		return false
	end
	if not npc:askAccept(`I gave the alchemy book to #p{jett.npc.bedin}# and asked him to begin work on the device. Unfortunately, I am too well known among those halls to deliver the supplies myself. Would you be willing to go in my stead?`) then
		npc:sayOk("Hmph, I suppose you want more incentive? Do I look like I'm running a charity?")
		return true
	end
	if quest:start() then
		npc:sayOk(`Take these materials and get back to him quickly. #p{jett.npc.bedin}# is in the #b#m{jett.field.alcadnoSociety}##k.`)
	end
	return true
end

local function rendezvous(quest: Quest): boolean
	if quest.state == jett.kNotStarted then
		if not quest:canStart() then
			return false
		end
		npc:sayNext("The Matter Disassembler is done... a little early at that! I suppose I have you to thank for the extra business I'll surely receive.")
		if not npc:askAccept("Would you be a lamb and see this through to the end? My client likes to be discreet, as you've seen, and I stand out in a crowd. I believe you would be an excellent candidate for deliverying the Matter Disassembler you were so instrumental in building.") then
			npc:sayOk("Come on, you did all that other stuff! Don't leave me hanging!")
			return true
		end
		if not quest:start() then
			return true
		end
		npc:sayNext("That's the entrepreneurial spirit! If this goes well, I'll give you a generous cut of the profits... Net, not gross. I have a business to run here.")
		npc:sayNextPrev(`The delivery instructions I was given told me to find a portal in #b#m{jett.field.desertOfDreams}##k. Sounds spooky, but I'm sure you'll survive.`)
		npc:sayOk("Just keep your eyes open and do not drop that thing!")
		return true
	end
	if quest.state ~= jett.kStarted then
		return false
	end
	if not quest:canComplete() then
		npc:sayOk(`The delivery instructions I was given told me to find a portal in #b#m{jett.field.desertOfDreams}##k. Sounds spooky, but I'm sure you'll survive.`)
		return true
	end
	npc:sayNext("I was sure you'd attempted to run off. Where is my money?")
	npc:sayNextPrev("Why are you just staring at me? Where is the money?! What did you do?!")
	if quest:complete() then
		npc:sayOk("I should have known better than to trust a ruffian like yourself with this sort of delicate work. I lost so many mesos on this deal!!")
	end
	return true
end

if jett.isJett(user) and user.level >= jett.secretTradeLevel then
	if secretTrade(user:quest(jett.quest.secretTrade)) then
		return
	end
	if assembly(user:quest(jett.quest.assembly)) then
		return
	end
	if rendezvous(user:quest(jett.quest.rendezvous)) then
		return
	end
end
npc:sayOk(greeting)
