// settings.c
// 
// -------------------------------------------------
// Copyright 2015-2026 Dominic Ford
//
// This file is part of EphemerisCompute.
//
// EphemerisCompute is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// EphemerisCompute is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with EphemerisCompute.  If not, see <http://www.gnu.org/licenses/>.
// -------------------------------------------------

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <gsl/gsl_math.h>

#include "coreUtils/asciiDouble.h"
#include "ephemCalc/orbitalElements.h"

#include "settings.h"


//! settings_default - Populate a settings structure with default settings for producing an ephemeris
//! \param i - The settings structure to populate

void settings_default(settings *i) {
    i->jd_min = 2451544.5;
    i->jd_max = 2451575.5;
    i->jd_step = 1.0;
    i->latitude = 0;
    i->longitude = 0;
    i->enable_topocentric_correction = 0;
    i->ra_dec_epoch = 2451545.0; // By default, use J2000 coordinates
    i->output_format = 0;
    i->use_orbital_elements = 0;
    i->output_constellations = 0;
    i->output_binary = 0;
    i->objects_count = 0;
    i->time_standard = "tt";
    i->objects_input_list = "jupiter";
    i->jd_list = NULL;
}

//! settings_display - Display a textual representation of a set of configuration settings
//! \param i - The settings structure to display
//! \param output - The output stream to write the settings to

void settings_display(const settings *i, FILE *output) {
    fprintf(output, "jd_min = %.18g\n", i->jd_min);
    fprintf(output, "jd_max = %.18g\n", i->jd_max);
    fprintf(output, "jd_step = %.18g\n", i->jd_step);
    fprintf(output, "time_standard = %s\n", i->time_standard);
    fprintf(output, "latitude = %.18g\n", i->latitude);
    fprintf(output, "longitude = %.18g\n", i->longitude);
    fprintf(output, "enable_topocentric_correction = %d\n", i->enable_topocentric_correction);
    fprintf(output, "ra_dec_epoch = %.18g\n", i->ra_dec_epoch);
    fprintf(output, "output_format = %d\n", i->output_format);
    fprintf(output, "use_orbital_elements = %d\n", i->use_orbital_elements);
    fprintf(output, "output_constellations = %d\n", i->output_constellations);
    fprintf(output, "output_binary = %d\n", i->output_binary);
    fprintf(output, "objects_count = %d\n", i->objects_count);
    fprintf(output, "objects_input_list = %s\n", i->objects_input_list);
    fprintf(output, "jd_list = %s\n", i->jd_list);
    fprintf(output, "\n");
}

//! jd_is_valid - Check whether a Julian date is finite, and within the range we are willing to compute
//! \param jd - The Julian date to check
//! \return - Boolean flag indicating whether the Julian date is valid

static int jd_is_valid(const double jd) {
    return gsl_finite(jd) && (jd >= -1e8) && (jd <= 1e8);
}

//! settings_validate - Check that the contents of a settings structure are valid, before producing the ephemeris
//! \param i - The settings structure to validate
//! \param status - Output status: 0 if the settings are valid; 1 otherwise
//! \param error_text - Output error message in the event that the settings are invalid

void settings_validate(const settings *i, int *status, char *error_text) {
    // Clear error status
    *status = 0;

    // Debugging code to output the settings in use
    //    {
    //        FILE *o;
    //        o = fopen("/tmp/ec_config", "a");
    //        settings_display(i, o);
    //        fclose(o);
    //    }

    // Check that Julian dates are within valid ranges
    if (!jd_is_valid(i->jd_min)) {
        *status = 1;
        snprintf(error_text, FNAME_LENGTH, "Invalid value of <jd_min>: %.12g.", i->jd_min);
        return;
    }
    if (!jd_is_valid(i->jd_max)) {
        *status = 1;
        snprintf(error_text, FNAME_LENGTH, "Invalid value of <jd_max>: %.12g.", i->jd_max);
        return;
    }
    if (!jd_is_valid(i->ra_dec_epoch)) {
        *status = 1;
        snprintf(error_text, FNAME_LENGTH, "Invalid value of <ra_dec_epoch>: %.12g.", i->ra_dec_epoch);
        return;
    }

    if (i->jd_list == NULL) {
        // Check that the range of time points is well-defined, and not unreasonably long
        if ((!gsl_finite(i->jd_step)) || (i->jd_step <= 0)) {
            *status = 1;
            snprintf(error_text, FNAME_LENGTH, "Invalid value of <jd_step>: %.12g.", i->jd_step);
            return;
        }
        if (i->jd_max < i->jd_min) {
            *status = 1;
            snprintf(error_text, FNAME_LENGTH, "<jd_max> must not be earlier than <jd_min>.");
            return;
        }
        const double steps_total = ceil((i->jd_max - i->jd_min) / i->jd_step);
        if (steps_total > MAX_STEPS) {
            *status = 1;
            snprintf(error_text, FNAME_LENGTH, "Too many time points (limit of %d).", MAX_STEPS);
            return;
        }
    } else {
        // Check that every entry in the explicit list of time points is a valid Julian date
        const char *scan = i->jd_list;
        long steps_total = 0;
        while (*scan != '\0') {
            char jd_string[FNAME_LENGTH];
            if (str_comma_separated_list_scan(&scan, jd_string, FNAME_LENGTH) == NULL) {
                *status = 1;
                snprintf(error_text, FNAME_LENGTH, "Over-long entry in <jd_list>.");
                return;
            }
            int char_count = 0;
            const double jd = get_float(jd_string, &char_count);
            if ((char_count < 1) || (jd_string[char_count] != '\0') || (!jd_is_valid(jd))) {
                *status = 1;
                snprintf(error_text, FNAME_LENGTH, "Invalid value in <jd_list>: <%.64s>.", jd_string);
                return;
            }
            if (++steps_total > MAX_STEPS) {
                *status = 1;
                snprintf(error_text, FNAME_LENGTH, "Too many time points (limit of %d).", MAX_STEPS);
                return;
            }
        }
    }

    // Check that we're using a recognised time standard
    if (i->time_standard == NULL) {
        *status = 1;
        snprintf(error_text, FNAME_LENGTH, "No time standard specified.");
        return;
    }
    if ((str_cmp_no_case(i->time_standard, "tt") != 0) && (str_cmp_no_case(i->time_standard, "utc") != 0)) {
        *status = 1;
        snprintf(error_text, FNAME_LENGTH, "Unrecognised time standard <%s>.", i->time_standard);
        return;
    }
}

//! settings_process - Process the contents of a settings structure before producing the ephemeris, converting the
//! comma-separated list of object names into a list of body IDs
//! \param i - The settings structure to process
//! \param status - Output status: 0 on success; 1 otherwise
//! \param error_text - Output error message in the event of failure

void settings_process(settings *i, int *status, char *error_text) {
    // Clear error status
    *status = 0;

    // Check that settings are valid
    settings_validate(i, status, error_text);
    if (*status) return;

    // Transfer the names of objects we are to compute ephemerides for from <i->objects_input_list> to <i->object_name>
    int k = 0, l = 0;
    while (i->objects_input_list[k] > '\0') {
        // Commas are used to separate object names on the command line
        if (i->objects_input_list[k] == ',') {
            if (l > 0) {
                i->object_name[i->objects_count][l] = '\0';
                i->objects_count++;
                l = 0;

                if (i->objects_count >= MAX_OBJECTS) {
                    *status = 1;
                    snprintf(error_text, FNAME_LENGTH, "Too many objects (limit of %d).", MAX_OBJECTS);
                    return;
                }
            }
            k++; // next character
            continue;
        }

        // All characters other than commas are part of object names
        if (l >= FNAME_LENGTH - 1) {
            *status = 1;
            snprintf(error_text, FNAME_LENGTH, "Object name too long.");
            return;
        }
        i->object_name[i->objects_count][l++] = i->objects_input_list[k++];
    }

    // Make sure that the last object is added to the list
    if (l > 0) {
        i->object_name[i->objects_count][l] = '\0';
        i->objects_count++;
    }

    // Loop over all the objects we are producing an ephemeris for
    for (k = 0; k < i->objects_count; k++) {
        i->body_id[k] = orbitalElements_searchBodyIdByObjectName(i->object_name[k]);

        if (i->body_id[k] < 0) {
            *status = 1;
            snprintf(error_text, FNAME_LENGTH, "Unrecognised object name <%s>", i->object_name[k]);
            //return;
        }
    }
}

//! settings_close - Delete any memory allocated within a settings structure
//! \param i - The settings structure to free

void settings_close(settings *i) {
}
