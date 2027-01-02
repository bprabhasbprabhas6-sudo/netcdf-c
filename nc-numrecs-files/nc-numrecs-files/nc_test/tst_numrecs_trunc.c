/*! \file

Copyright 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2000, 2001, 2002,
2003, 2004, 2005, 2006, 2007, 2008, 2009, 2010, 2011, 2012, 2013, 2014,
2015, 2016, 2017, 2018
University Corporation for Atmospheric Research/Unidata.

See \ref copyright file for more info.

*/

#include <config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netcdf.h>

/* nc_get_NC() reads the numrecs field of a classic-format header
 * straight out of the header stream. Every other field read in the
 * walk is bounds-checked against the stream (via check_v1hs()); the
 * numrecs read was not, so a header that ends right after the magic
 * made the read walk past the end of the file contents (see GitHub
 * issue #3468 -- demonstrated with nc_open_mem and ASan). numrecs is
 * X_SIZEOF_INT64 bytes in CDF-5 and X_SIZEOF_SIZE_T bytes in CDF-1/2;
 * in both cases a header truncated inside the numrecs field must be
 * rejected with NC_ETRUNC, the code this file already uses for
 * truncated header strings.
 */

#define FILE_CDF5_TRUNC "tst_numrecs_trunc_cdf5.nc"
#define FILE_VALID "tst_numrecs_trunc_ok.nc"

static int nerrs = 0;

static void
write_file(const char *path, unsigned char *bytes, size_t n) {
	FILE *fp = fopen(path, "wb");
	if (fp == NULL) {
		printf("FAIL: cannot write %s\n", path);
		nerrs++;
	} else {
		fwrite(bytes, 1, n, fp);
		fclose(fp);
	}
}

static void
check_open(const char *what, const char *path, int expected) {
	int ncid = -1;
	int err = nc_open(path, NC_NOWRITE, &ncid);
	if (err != expected) {
		printf("FAIL: %s: expected %d (%s), got %d (%s)\n",
		       what, expected, nc_strerror(expected), err,
		       nc_strerror(err));
		nerrs++;
	} else if (ncid != -1) {
		nc_close(ncid);
	}
}

/* "CDF\05" + 4 zero bytes: 5 bytes remain after the magic, numrecs
 * wants 8 in CDF-5. Reproducer of issue #3468. */
static void
cdf5_truncated(void) {
	unsigned char bytes[9] = {'C', 'D', 'F', 0x05, 0, 0, 0, 0, 0};
	write_file(FILE_CDF5_TRUNC, bytes, sizeof(bytes));
	check_open("truncated CDF-5 numrecs", FILE_CDF5_TRUNC, NC_ETRUNC);
}

/* Control: a valid all-empty CDF-5 file still opens. */
static void
cdf5_valid(void) {
	unsigned char hdr[48];
	size_t o = 0;
	int ncid = -1, err;

	memcpy(hdr + o, "CDF\x05", 4); o += 4;
	memset(hdr + o, 0, 8); o += 8;  /* numrecs = 0 */
	memset(hdr + o, 0, 4); o += 4;  /* dim_list ABSENT */
	memset(hdr + o, 0, 8); o += 8;
	memset(hdr + o, 0, 4); o += 4;  /* gatt_list ABSENT */
	memset(hdr + o, 0, 8); o += 8;
	memset(hdr + o, 0, 4); o += 4;  /* var_list ABSENT */
	memset(hdr + o, 0, 8); o += 8;

	write_file(FILE_VALID, hdr, o);
	err = nc_open(FILE_VALID, NC_NOWRITE, &ncid);
	if (err != NC_NOERR) {
		printf("FAIL: valid file: expected NC_NOERR, got %d (%s)\n",
		       err, nc_strerror(err));
		nerrs++;
	} else {
		err = nc_close(ncid);
		if (err != NC_NOERR) {
			printf("FAIL: valid file: nc_close returned %d (%s)\n",
			       err, nc_strerror(err));
			nerrs++;
		}
	}
}

int
main(void) {
	cdf5_truncated();
	cdf5_valid();

	(void) remove(FILE_CDF5_TRUNC);
	(void) remove(FILE_VALID);

	if (nerrs) {
		printf("FAIL: %d error(s) in tst_numrecs_trunc\n", nerrs);
		return 1;
	}
	printf("PASS: tst_numrecs_trunc\n");
	return 0;
}
