/* What each error of the filing systems means, in words. Most are ADFS's own. */
#include "filing.h"

const char *filing_error_text(uint32_t number)
{
    switch (number) {
    case FILING_MAP_FULL:
        return "Map full";
    case FILING_BROKEN_DIRECTORY:
        return "Broken directory";
    case FILING_BAD_MAP:
        return "Bad map";
    case FILING_BAD_RENAME:
        return "Bad rename";
    case FILING_DIRECTORY_FULL:
        return "Directory full";
    case FILING_DIRECTORY_NOT_EMPTY:
        return "Directory not empty";
    case FILING_OUTSIDE_FILE:
        return "Outside file";
    case FILING_IN_USE:
        return "In use elsewhere";
    case FILING_LOCKED:
        return "Locked";
    case FILING_ALREADY_EXISTS:
        return "Already exists";
    case FILING_DISC_FULL:
        return "Disc full";
    case FILING_DISC_ERROR:
        return "Disc error";
    case FILING_BAD_NAME:
        return "Bad name";
    case FILING_NOT_FOUND:
        return "Not found";
    default:
        return "Unknown error";
    }
}
