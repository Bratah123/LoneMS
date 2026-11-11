return {
    fields = { 910510410 },
    returnField = 105000000,
    timeLimit = 1200,
    onEnter = function(instance: Instance, user: User, fieldId: number)
        if instance.state.cleared == true then
            user:quest(24084):setRecord("1")
            if not user:quest(24084):complete() then
                user:message("Make room for your quest rewards, then speak to Audish or use the exit.")
                if user.field:findNpc(1033227) == 0 then user.field:spawnNpc(1033227, 1350, -166) end
                return
            end
            user:message("There was no Flame of Revival. Audish lured you into a Black Wing ambush!")
            instance:finish()
        elseif instance.state.spawned == nil then
            instance.state.spawned = true
            for index = 0, 4 do
                instance:spawnMobs(fieldId, 9300433, 600 + index * 120, -166)
            end
            user:message("The door closes behind you. Defeat the Black Wing henchmen!")
        end
    end,
    onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
        if templateId == 9300433 and instance:mobCount(fieldId, 9300433) == 0 then
            instance.state.cleared = true
            instance:setTimer("cleared", 2)
        end
    end,
    onTimer = function(instance: Instance, name: string)
        if name == "cleared" then instance:warpAll(910510410) end
    end,
}
