-- A small settings menu for the glasses. Attach it to a Text widget.
--
-- Open and close:  Start on a gamepad, or Tab / M on a keyboard
-- Move:            d-pad or arrow keys, up and down
-- Change:          d-pad or arrow keys, left and right
-- Choose:          A on a gamepad, or Enter
--
-- People differ a lot in how much 3D depth is comfortable, so a game for the glasses should
-- let the player turn it down. This is a starting point: copy it into your project and
-- restyle it, or read it for how the Xreal functions are used.

XrealComfortMenu = {
    OpenAtStart = false,
}

local EYE_STEP = 0.004      -- world units per press
local EYE_MAX = 0.08
local CONVERGENCE_STEP = 0.25
local CONVERGENCE_MIN = 0.5
local CONVERGENCE_MAX = 20.0

local function onOff(value)
    if value then
        return "On"
    end
    return "Off"
end

local function clamp(value, low, high)
    if value < low then
        return low
    end
    if value > high then
        return high
    end
    return value
end

-- Each row has a label, a way to show its value, and what left/right (change) or A (choose)
-- does to it. change is called with -1 or 1.
local function buildRows()
    return {
        {
            label = "Recenter view",
            value = function() return "" end,
            choose = function() Xreal.Recenter() end,
        },
        {
            label = "3D",
            value = function()
                if not Xreal.HasStereo() then
                    return "Not available here"
                end
                return onOff(Xreal.IsStereo())
            end,
            change = function() Xreal.SetStereo(not Xreal.IsStereo()) end,
            choose = function() Xreal.SetStereo(not Xreal.IsStereo()) end,
        },
        {
            label = "3D format",
            value = function()
                if Xreal.IsHalfSbs() then
                    return "Half SBS"
                end
                return "Full SBS"
            end,
            change = function() Xreal.SetHalfSbs(not Xreal.IsHalfSbs()) end,
            choose = function() Xreal.SetHalfSbs(not Xreal.IsHalfSbs()) end,
        },
        {
            label = "Depth",
            -- Shown as a percentage of normal eye spacing, which means more to a player
            -- than a distance in world units.
            value = function()
                return string.format("%d%%", math.floor(Xreal.GetEyeSeparation() / 0.064 * 100 + 0.5))
            end,
            change = function(direction)
                Xreal.SetEyeSeparation(clamp(Xreal.GetEyeSeparation() + direction * EYE_STEP, 0, EYE_MAX))
            end,
        },
        {
            label = "Screen distance",
            value = function() return string.format("%.2f", Xreal.GetConvergence()) end,
            change = function(direction)
                Xreal.SetConvergence(clamp(
                    Xreal.GetConvergence() + direction * CONVERGENCE_STEP, CONVERGENCE_MIN, CONVERGENCE_MAX))
            end,
        },
        {
            label = "Glasses",
            value = function()
                if Xreal.IsTracking() then
                    return string.format("Tracking, %d readings/s", Xreal.GetSampleRate())
                end
                return Xreal.GetStatus()
            end,
        },
    }
end

function XrealComfortMenu:GatherProperties()
    return {
        { name = "OpenAtStart", type = DatumType.Bool },
    }
end

function XrealComfortMenu:Start()
    self.rows = buildRows()
    self.index = 1
    self.open = self.OpenAtStart
    self:Redraw()
end

function XrealComfortMenu:Redraw()
    if not self.open then
        self:SetText("")
        return
    end

    local lines = { "GLASSES" }
    for i, row in ipairs(self.rows) do
        local marker = "  "
        if i == self.index then
            marker = "> "
        end
        local value = row.value()
        if value ~= "" then
            lines[#lines + 1] = marker .. row.label .. ":  " .. value
        else
            lines[#lines + 1] = marker .. row.label
        end
    end
    self:SetText(table.concat(lines, "\n"))
end

function XrealComfortMenu:Tick(deltaTime)
    if Xreal == nil then
        return
    end

    if Input.IsGamepadPressed(Gamepad.Start) or Input.IsKeyJustDown(Key.Tab) or Input.IsKeyJustDown(Key.M) then
        self.open = not self.open
        self:Redraw()
        return
    end

    if not self.open then
        return
    end

    local row = self.rows[self.index]

    if Input.IsGamepadPressed(Gamepad.Up) or Input.IsKeyJustDown(Key.Up) then
        self.index = self.index - 1
        if self.index < 1 then
            self.index = #self.rows
        end
    elseif Input.IsGamepadPressed(Gamepad.Down) or Input.IsKeyJustDown(Key.Down) then
        self.index = self.index + 1
        if self.index > #self.rows then
            self.index = 1
        end
    elseif Input.IsGamepadPressed(Gamepad.Left) or Input.IsKeyJustDown(Key.Left) then
        if row.change then
            row.change(-1)
        end
    elseif Input.IsGamepadPressed(Gamepad.Right) or Input.IsKeyJustDown(Key.Right) then
        if row.change then
            row.change(1)
        end
    elseif Input.IsGamepadPressed(Gamepad.A) or Input.IsKeyJustDown(Key.Enter) then
        if row.choose then
            row.choose()
        end
    end

    -- Redrawn every frame while open, because the status row changes by itself.
    self:Redraw()
end
