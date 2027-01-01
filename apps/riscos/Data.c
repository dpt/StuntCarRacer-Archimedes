/**
 * Data.c
 *
 * This file is part of "Stunt Car Racer in C".
 *
 * This project recreates the Commodore Amiga version of the racing game
 * "Stunt Car Racer" in portable C code. It is free software provided without
 * warranty in the interests of education and software preservation.
 *
 * The original game and design is copyright (c) 1989 Geoff Crammond.
 * The recreated version is copyright (c) 2026-2027 David Thomas.
 */

/* Notes
 *
 * The data file holds only the parts of the original program that the game
 * reads. It starts with a word that marks it and the number of parts, then
 * gives the offset and length of each, then the parts themselves. All are
 * little-endian words. tools/extract.py makes the file.
 */

#include <string.h>

#include "StuntCarRacer/StuntCarRacer.h"

#include "swi.h"

#include "Data.h"

/* ----------------------------------------------------------------------- */

#define DATA_MARK  0x31524353 /* "SCR1" */
#define MOST_PARTS 32

/* Reason codes */
#define FIND_CLOSE 0x00
#define FIND_OPEN  0x4f /* to read; an error if it is missing */
#define GBPB_READ  4    /* from the file's pointer */

/* Part of the data */
typedef struct part
{
  u32 offset; /* place in the original program */
  u32 length; /* bytes */
} part_t;

/* ----------------------------------------------------------------------- */

/**
 * Read from a file
 *
 * Goes on from the last byte read.
 *
 * \param[in]  file   Handle of the file.
 * \param[out] to     Place for the bytes.
 * \param[in]  length Number of bytes.
 *
 * \return            Non-zero if all the bytes were there.
 */
static int read_bytes(int file, void *to, u32 length)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = GBPB_READ;
  regs.r[1] = file;
  regs.r[2] = (int)to;
  regs.r[3] = length;
  return !SWI(OS_GBPB, &regs) && regs.r[3] == 0;
}

/**
 * Read the parts of an open data file
 *
 * Checks that each part lies inside the data.
 *
 * \param[in]  file Handle of the file.
 * \param[out] data The data.
 *
 * \return          Non-zero if the whole file was good.
 */
static int read_parts(int file, u8 *data)
{
  u32    start[2];          /* mark and number of parts */
  part_t parts[MOST_PARTS]; /* parts */
  u32    i;                 /* part */

  if (!read_bytes(file, start, sizeof(start)) || start[0] != DATA_MARK ||
      start[1] > MOST_PARTS ||
      !read_bytes(file, parts, start[1] * sizeof(part_t)))
    return 0;
  for (i = 0; i < start[1]; i++)
    if (parts[i].offset > SCR_FULL_SIZE ||
        parts[i].length > SCR_FULL_SIZE - parts[i].offset ||
        !read_bytes(file, data + parts[i].offset, parts[i].length))
      return 0;
  return 1;
}

/**
 * Load the data file
 *
 * Leaves zeros where the file has nothing.
 *
 * \param[in]  name Name of the file.
 * \param[out] data Place for SCR_FULL_SIZE bytes.
 *
 * \return          Non-zero if the whole file was good.
 */
int data_load(const char *name, u8 *data)
{
  swi_regs regs;    /* registers */
  int      file;    /* handle */
  int      is_good; /* whether the whole file was good */

  memset(data, 0, SCR_FULL_SIZE);
  memset(&regs, 0, sizeof(regs));
  regs.r[0] = FIND_OPEN;
  regs.r[1] = (int)name;
  if (SWI(OS_Find, &regs) || regs.r[0] == 0)
    return 0;
  file    = regs.r[0];
  is_good = read_parts(file, data);

  regs.r[0] = FIND_CLOSE;
  regs.r[1] = file;
  SWI(OS_Find, &regs);
  return is_good;
}
