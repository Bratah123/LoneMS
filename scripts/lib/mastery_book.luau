--!strict
return function(npc: Npc, item: Item, masterLevel: number, requiredLevel: number)
	local skills = item:masterySkills(masterLevel, requiredLevel)
	if #skills == 0 then
		npc:sayOk(`No skills qualify for this book yet. A skill must be at least level {requiredLevel} and have a mastery limit below {masterLevel}.`)
		return
	end
	local choices = {}
	for _, id in skills do
		table.insert(choices, `#s{id}# #q{id}#`)
	end
	local choice = npc:askMenu(`Which skill should have its mastery limit raised to {masterLevel}?`, choices)
	local id = skills[choice + 1]
	if id ~= nil and not item:useMasteryBook(id, masterLevel, requiredLevel) then
		npc:sayOk("The book or the selected skill is no longer available.")
	end
end
