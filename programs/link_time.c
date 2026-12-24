/* Panos's procedures for times and dates. link.h explains these files. */
#include "link.h"
#include "../panos/time_and_date.h"

/* ---- TimeAndDate ---- */

VALUE(binary_time, TimeAndDate_BinaryTime(P(0)))
ACTION(x_binary_time, TimeAndDate_XBinaryTime(P(0)))
VALUE(set_binary_time, TimeAndDate_SetBinaryTime(P(0)))
ACTION(x_set_binary_time, TimeAndDate_XSetBinaryTime(P(0)))
VALUE(binary_time_of_standard_time, TimeAndDate_BinaryTimeOfStandardTime(P(0), P(1), a[2]))
ACTION(x_binary_time_of_standard_time, TimeAndDate_XBinaryTimeOfStandardTime(P(0), P(1), a[2]))
VALUE(binary_time_of_textual_time, TimeAndDate_BinaryTimeOfTextualTime(P(0), P(1), a[2]))
ACTION(x_binary_time_of_textual_time, TimeAndDate_XBinaryTimeOfTextualTime(P(0), P(1), a[2]))
VALUE(standard_time_of_binary_time, TimeAndDate_StandardTimeOfBinaryTime(P(0), a[1], P(2), P(3)))
VALUE(x_standard_time_of_binary_time, TimeAndDate_XStandardTimeOfBinaryTime(P(0), a[1], P(2)))
VALUE(textual_time_of_binary_time, TimeAndDate_TextualTimeOfBinaryTime(P(0), a[1], P(2), P(3)))
VALUE(x_textual_time_of_binary_time, TimeAndDate_XTextualTimeOfBinaryTime(P(0), a[1], P(2)))
VALUE(time, TimeAndDate_Time(P(0), a[1], P(2)))
VALUE(x_time, TimeAndDate_XTime(P(0), a[1]))
VALUE(standard_time, TimeAndDate_StandardTime(P(0), a[1], P(2)))
VALUE(x_standard_time, TimeAndDate_XStandardTime(P(0), a[1]))
VALUE(date, TimeAndDate_Date(P(0), a[1], P(2)))
VALUE(x_date, TimeAndDate_XDate(P(0), a[1]))
VALUE(time_and_date, TimeAndDate_TimeAndDate(P(0), a[1], P(2)))
VALUE(x_time_and_date, TimeAndDate_XTimeAndDate(P(0), a[1]))

static const struct link_procedure timeanddate_procedures[] = {
    {"BinaryTime", {binary_time, 1}, {x_binary_time, 1}},
    {"SetBinaryTime", {set_binary_time, 1}, {x_set_binary_time, 1}},
    {
        "BinaryTimeOfStandardTime",
        {binary_time_of_standard_time, 3},
        {x_binary_time_of_standard_time, 3},
    },
    {
        "BinaryTimeOfTextualTime",
        {binary_time_of_textual_time, 3},
        {x_binary_time_of_textual_time, 3},
    },
    {
        "StandardTimeOfBinaryTime",
        {standard_time_of_binary_time, 4},
        {x_standard_time_of_binary_time, 3},
    },
    {
        "TextualTimeOfBinaryTime",
        {textual_time_of_binary_time, 4},
        {x_textual_time_of_binary_time, 3},
    },
    {"Time", {time, 3}, {x_time, 2}},
    {"StandardTime", {standard_time, 3}, {x_standard_time, 2}},
    {"Date", {date, 3}, {x_date, 2}},
    {"TimeAndDate", {time_and_date, 3}, {x_time_and_date, 2}},
};

static const struct link_module modules[] = {
    LINK_MODULE("TimeAndDate", timeanddate_procedures),
};

const struct link_file link_time = LINK_FILE(modules);
