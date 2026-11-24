--!strict
local ellin = {}

local quests = {
	{ id = 31200, startNpc = 9071000, endNpc = 0, text = "The Broken Gate of Time in Helios Tower's 101st floor leads to Maple World's past. Travel through it and meet Yuris at Altaire Camp." },
	{ id = 31201, startNpc = 2131002, endNpc = 2131003, text = "You look just like Kao! Speak to Loha here in Altaire Camp. She has been looking for you." },
	{ id = 31202, startNpc = 2131003, endNpc = 2131007, text = "Tess was supposed to help gather supplies for Sion. Find him beside the Altaire Barrier Stone." },
	{ id = 31203, startNpc = 2131007, endNpc = 2131003, text = "Collect 50 #t4000436# from #o4250000# in the forest and bring them to Loha." },
	{ id = 31204, startNpc = 2131003, endNpc = 2131000, text = "You still insist you are not Kao? Speak to Athena Pierce in the Altaire Camp Conference Room." },
	{ id = 31205, startNpc = 2131000, endNpc = 2131001, text = "Our expedition depends on the barrier protecting this camp. Meet Perzen on the right side of Altaire Camp." },
	{ id = 31207, startNpc = 2131002, endNpc = 2133000, text = "I have a craving for sweet and sour fruit. Ask Ellin at #m300030010# if she has any." },
	{ id = 31208, startNpc = 2133000, endNpc = 2133000, text = "I can give Yuris some fruit. First, please bring me 50 #t4000436# from the Mossy Snails." },
	{ id = 31209, startNpc = 2133000, endNpc = 2131002, text = "Take these fresh Oranges to Yuris at Altaire Camp. She and her child need their strength." },
	{ id = 31211, startNpc = 2131000, endNpc = 2132003, text = "Something is wrong in the forest. Speak to Shadrion at #m300020000# about the southern forest." },
	{ id = 31212, startNpc = 2132003, endNpc = 2131000, text = "Defeat 150 #o4250001# and report the violent forest creatures to Athena Pierce in the Conference Room." },
	{ id = 31215, startNpc = 2131003, endNpc = 2131005, text = "Visit Sion in the Tent House and ask whether little Crawls with Balrog liked his snail porridge." },
	{ id = 31216, startNpc = 2131005, endNpc = 2131003, text = "Crawls with Balrog has a high fever! Please tell Loha his symptoms and ask for medicine." },
	{ id = 31217, startNpc = 2131003, endNpc = 2131001, text = "I have no medicine left. Ask Perzen at Altaire Camp whether he can help the child." },
	{ id = 31218, startNpc = 2131001, endNpc = 2131001, text = "Bring me 50 #t4000437# from #o5250000#. I can use them to make fever medicine." },
	{ id = 31219, startNpc = 2131005, endNpc = 2132002, text = "The child is recovering, but I worry about Rius. Find him in the western forest at #m300010200#." },
	{ id = 31220, startNpc = 2132002, endNpc = 2132002, text = "Collect 100 #t4000439# from the Stone Bugs around #m300010100# and #m300010200#. Then I can finish my research and return to Sion." },
	{ id = 31221, startNpc = 2131003, endNpc = 2132000, text = "A giant boar is threatening Boulder Mountain. Ask Kanderune at #m300010400# what he has discovered." },
	{ id = 31222, startNpc = 2132000, endNpc = 2132000, text = "Clear the approach to Boulder Mountain by defeating 100 #o5250002#, then report to me." },
	{ id = 31223, startNpc = 2132000, endNpc = 2132000, text = "Defeat 150 #o5250003# and Chao inside Boulder Mountain Cave. Bring me Chao's Tusk, #t4000674#, as proof." },
	{ id = 31224, startNpc = 2132000, endNpc = 2131003, text = "Take this Chao's Tusk to Loha at Altaire Camp. Everyone will be relieved to hear the mountain is safe." },
	{ id = 31225, startNpc = 2131002, endNpc = 2133000, text = "Ask Ellin at #m300030010# what color she would like for her communication device." },
	{ id = 31226, startNpc = 2133000, endNpc = 2131000, text = "The fairies are conspiring with the Black Mage! Warn Athena Pierce in the Altaire Camp Conference Room." },
	{ id = 31227, startNpc = 2131000, endNpc = 2131008, text = "Perzen has come to the Conference Room. Speak to him about the danger facing Victoria Island." },
	{ id = 31228, startNpc = 2131008, endNpc = 2131001, text = "Stop the poison spreading through the forest. Defeat 150 Ancient Fairies and 150 Shining Fairies, then meet me outside at Altaire Camp." },
	{ id = 31229, startNpc = 2131001, endNpc = 2131001, text = "Ephenia has joined forces with the Black Mage. Defeat her beyond #m300030300# and return to me. Victoria Island depends on you." },
}

local function availableQuests(npc: Npc, user: User): ({ typeof(quests[1]) }, { string })
	local choices: { string } = {}
	local available: { typeof(quests[1]) } = {}
	for _, row in quests do
		local quest = user:quest(row.id)
		local ending = row.endNpc == npc.id or (row.endNpc == 0 and row.startNpc == npc.id)
		if quest.state == 1 and (ending or row.startNpc == npc.id) then
			table.insert(available, row)
			table.insert(choices, (ending and quest:canComplete(row.endNpc) and "[Complete] " or "[In progress] ") .. quest.name)
		elseif quest.state == 0 and row.startNpc == npc.id and quest:canStart(npc.id) then
			table.insert(available, row)
			table.insert(choices, "[Start] " .. quest.name)
		end
	end
	return available, choices
end

function ellin.hasTalk(npc: Npc, user: User): boolean
	local available = availableQuests(npc, user)
	return #available > 0
end

function ellin.npcTalk(npc: Npc, user: User): boolean
	local available, choices = availableQuests(npc, user)
	if #available == 0 then return false end
	local selected = npc:askMenu("What would you like to discuss about Ellin Forest?", choices)
	local row = available[selected + 1]
	if row == nil then return true end
	local quest = user:quest(row.id)
	if quest.state == 0 then
		if not npc:askAccept(row.text) then return true end
		if not quest:start(npc.id) then
			npc:sayOk("Check your quest requirements and make room in your inventory, then speak to me again.")
			return true
		end
		if row.endNpc == 0 and quest:canComplete() then
			if not quest:complete() then
				npc:sayOk("Make room for your rewards and speak to me again.")
				return true
			end
		end
		npc:sayOk(row.text)
	elseif quest.state == 1 then
		local ending = row.endNpc == npc.id or (row.endNpc == 0 and row.startNpc == npc.id)
		if ending and quest:canComplete(row.endNpc) then
			if quest:complete(row.endNpc) then
				npc:sayOk("Thank you. Your help has made a difference to the people of Altaire Camp.")
			else
				npc:sayOk("Make room for your rewards and speak to me again.")
			end
		else
			npc:sayOk(row.text)
		end
	end
	return true
end

function ellin.talk(npc: Npc, user: User)
	if not ellin.npcTalk(npc, user) then
		npc:sayOk("The people of Altaire Camp need help. Begin with Spiegelmann's Invitation to Ellin Forest at level 95, then speak to Yuris. Your Quest window shows who needs you next.")
	end
end

function ellin.enterChao(user: User)
	if user.fieldId ~= 300010410 then return end
	if user.level < 95 or user:quest(31223).state == 0 then
		user:message("Speak to Kanderune and accept Boulder Mountain Menace before entering Chao's cave.")
		return
	end
	user:createInstance("ellin_chao")
end

function ellin.enterEphenia(user: User)
	if user.fieldId ~= 300030300 then return end
	if user.level < 95 or user:quest(31229).state == 0 then
		user:message("Speak to Perzen and accept Lady of the Corrupted Forest before confronting Ephenia.")
		return
	end
	user:createInstance("ellin_ephenia")
end

return ellin
