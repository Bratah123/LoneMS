--!strict
-- Ryden (1057001), the Secret Garden: the first quest, Huey's job (2619) and the confrontation in 910350230
local dualBlade = require("lib/dual_blade")

local function confront()
	local darkLord = npc:speaker(dualBlade.npc.darkLord)
	npc:sayNext("There you are, Jin. I'll get straight to the point. We know about the history books, your diary, Jeppi... and Tristan.")
	darkLord:sayNextPrev("So the Dual Blades finally crawled out of the shadows. Ryden. And Syl's little spy, I take it.")
	npc:sayNextPrev("Tristan's spirit says you didn't kill Lady Syl's father. Is it true?")
	darkLord:sayNextPrev("...It is. The enemy who twists the history of Maple World killed him, and Tristan too, and used little Syl to do it. I let her believe I was the murderer, so she would never go looking for that enemy.")
	npc:sayNextPrev("So you let her hate you all these years? To protect her?")
	darkLord:sayNextPrev("If her hatred kept her alive, it was a small price to pay. I'm sorry. Truly.")
	user:quest(dualBlade.quest.confrontation):setRecord(dualBlade.confrontationDone)
	user:quest(dualBlade.quest.truthCannotBeHidden):complete()
	npc:sayOk("Lady Syl has to know the truth. Talk to me when you're ready, and I'll give you my report for her.")
end

local function embark()
	local quest = user:quest(dualBlade.quest.embarking)
	if quest.state ~= dualBlade.kNotStarted then
		npc:sayOk("Shiba is waiting for you. Press up at the portal to the east.")
		return
	end
	npc:sayNext(`You're kind of an oddball, aren't you, {user.name}? Choosing to become a Dual Blade... Whelps, we'd better get you started.`)
	npc:sayNextPrev("To be a Dual Blade, there are just two things you need to know. First, #bwe dual-wield weapons#k. Second, #bLady Syl is our leader#k. Her word goes.")
	npc:sayNextPrev("Besides that, we're Thieves that stay in the shadows. We don't want the other Thieves in Kerning City to know we're around, because... Never mind, I'll fill you in on that later.")
	if not npc:askAccept("I hate to say this, but your arms look a little scrawny. How about you go get yourself some training? We have a guy who specializes in getting chicken-limbs like you up to speed.") then
		npc:sayOk("You're off to a poor start with an attitude like that.")
		return
	end
	if not quest:start() then
		npc:sayOk("Hm. Come back to me later.")
		return
	end
	npc:sayOk("The guy's name is #bShiba#k. Press up at the portal to the east, and he'll be waiting.")
end

-- 2618 and 2619 when Huey, hidden by the client, cannot be found in Perion
local function stealTheGoods(): boolean
	local package = user:quest(dualBlade.quest.investigatingThePackage)
	if package.state ~= dualBlade.kStarted then
		return false
	end
	local stealing = user:quest(dualBlade.quest.stealingTheGoods)
	if not user:hasItem(dualBlade.item.darkLordsDelivery) then
		if stealing.state == dualBlade.kNotStarted then
			npc:sayNext("Huey won't even look at you? That kid hides from everyone he doesn't know. Leave him to me. I'll tell him you're there to help.")
			dualBlade.offerLostPackages(npc, user)
			return true
		end
		if stealing.state ~= dualBlade.kStarted or not dualBlade.returnLostPackages(npc, user) then
			return true
		end
	end
	npc:sayNext("The Dark Lord's package... Don't mind if I do...")
	if package:complete() then
		npc:sayOk("A book? About...history? How dreadfully ordinary. We'll have to analyze this and get it back to the Dark Lord before he realizes it's missing. I'll handle that part.")
	end
	return true
end

if user.fieldId == dualBlade.field.confrontationHideout
	and dualBlade.isStarted(user, dualBlade.quest.truthCannotBeHidden)
	and user:quest(dualBlade.quest.confrontation).record ~= dualBlade.confrontationDone
then
	confront()
	return
end
if user.fieldId == dualBlade.field.startingPlace then
	embark()
	return
end
if stealTheGoods() then
	return
end
npc:sayOk("What brings you here?")
