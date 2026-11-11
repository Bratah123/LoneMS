return {
    fields = { 100000000 },
    returnField = 100000201,
    timeLimit = 1200,
    onEnter = function(instance: Instance, user: User, fieldId: number)
        if instance.state.cleared == true then
            require("lib/mercedes").mark(user, 24095)
            user:message("The spy fled. Return to Athena Pierce before the Black Wings reach Elluel.")
            instance:finish()
        elseif instance.state.spawned == nil then
            instance.state.spawned = true
            instance:spawnMobs(fieldId, 9300428, user.x + 120, user.y)
            user:message("Black Wing Henchman: Hand over Mistelteinn!")
        end
    end,
    onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
        if templateId == 9300428 then
            instance.state.cleared = true
            instance:setTimer("cleared", 2)
        end
    end,
    onTimer = function(instance: Instance, name: string)
        if name == "cleared" then instance:warpAll(100000000) end
    end,
}
