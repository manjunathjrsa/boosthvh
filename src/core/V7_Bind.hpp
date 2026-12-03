#pragma once

struct V7_Bind
{
    int Key = 0;
    unsigned int Stamp = 0;
    bool Was_Down = false, Latched = false, Toggle = false;
    bool Input_Was_Blocked = false;

    bool Update(int key, bool toggle, bool input_allowed, bool down, unsigned int& serial)
    {
        if (key != Key || toggle != Toggle)
        {
            *this = {};
            Key = key;
            Toggle = toggle;
        }

        // Returning to gameplay with a held key does not start a new toggle press.
        if (input_allowed && down && !Was_Down && (!toggle || !Input_Was_Blocked))
        {
            Stamp = ++serial;
            if (toggle) Latched = !Latched;
        }
        Input_Was_Blocked = !input_allowed;
        Was_Down = down;
        return input_allowed && (toggle ? Latched : down);
    }
};
