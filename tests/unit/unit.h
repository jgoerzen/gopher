/*
 * unit.h
 * Shared code for the unit tests.
 *
 * Each test program has one suite and calls run_suite() from main().  They
 * use the check library and link with object/libgopher.a.
 */

#ifndef GOPHER_UNIT_H
#define GOPHER_UNIT_H

#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <check.h>

/* Seconds before check kills a test that hangs */
#define UNIT_TIMEOUT 60

/*
 * Run the suite s and return the exit status for main()
 */
static int
run_suite(Suite *s)
{
     SRunner *sr = srunner_create(s);
     int failed;

     srunner_run_all(sr, CK_NORMAL);
     failed = srunner_ntests_failed(sr);
     srunner_free(sr);
     return (failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}

#endif /* GOPHER_UNIT_H */
