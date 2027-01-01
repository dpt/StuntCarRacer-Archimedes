/**
 * Sound.c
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
 * Sound for the Archimedes
 *
 * VIDC plays four channels in turn, and each stands for one of the Amiga's, so
 * there is nothing to mix. The Amiga had two on each side, but here all are in
 * the middle. VIDC wants logarithms: as each sample always plays
 * at the same volume we convert them all at the start. What is left for each
 * byte of output is to step through the sample.
 *
 * RISC OS calls our channel handler in IRQ mode each time it needs a buffer.
 * The return address is in R14, R12 points to the start of the buffer and R10
 * to its end. The handler belongs to this program, so it must go before the
 * program does.
 *
 * ponytail: a crash leaves the handler in place. An exit handler would remove
 * it, if the program is ever to crash.
 */

#include <string.h>

#include "swi.h"

#include "Sound.h"

/* ----------------------------------------------------------------------- */

#define CHANNELS 4

/* Microseconds for each byte of a channel. A longer time loses high notes, and
 * a shorter one takes more of the processor. */
#define OUTPUT_PERIOD 64
#define OUTPUT_RATE   (1000000 / OUTPUT_PERIOD)

/* Bytes of a channel in each buffer: a multiple of 16, for about 10 ms */
#define OUTPUT_LENGTH 160

#define ONE (1 << 16) /* a byte of a sample, as a step */

/* What to divide by a period to get a step */
#define SAMPLE_STEP ((u32)((double)SCR_SOUND_CLOCK * ONE / OUTPUT_RATE))
#define ENGINE_STEP ((u32)((double)SCR_ENGINE_CLOCK * ONE / OUTPUT_RATE))

#define AMPLITUDE_SCALE (1 << 18) /* from a byte times its volume to 32 bits */

#define CENTRE 0 /* stereo position */

/**
 * One of the Amiga's channels.
 */
typedef struct channel
{
  const u8 *bytes;     /* the sample, in VIDC's format */
  u32       position;  /* in it, in ONEs */
  u32       end;       /* its length, in ONEs, or 0 when silent */
  u32       step;      /* for each byte of output */
  u32       next_step; /* to use when the sample repeats, or 0 to stop */
} channel_t;

/**
 * What Sound_Configure uses.
 */
typedef struct configuration
{
  int  channels;
  int  length;    /* bytes for each channel */
  int  period;    /* microseconds for each byte */
  int *handler;   /* block of four pointers */
  int *scheduler; /* not changed */
} configuration_t;

static volatile channel_t channels[CHANNELS];   /* the interrupt reads these */
static channel_t          samples[SCR_SAMPLES]; /* ready to play */
static int                sample_channel[SCR_SAMPLES];
static u32                engine_step;
static int                handler[4];
static configuration_t    old;                 /* to put back */
static int                old_state;           /* of Sound_Enable */
static int                old_image[CHANNELS]; /* stereo positions */

/* ----------------------------------------------------------------------- */

/* The entry to the handler. Interrupts must stay off as the C code uses R14. */
__asm__(".text\n"
        "sound_handler:\n"
        "	stmfd	sp!, {r0-r12, lr}\n"
        "	mov	r0, r12\n"
        "	mov	r1, r10\n"
        "	bl	sound_fill\n"
        "	ldmfd	sp!, {r0-r12, pc}\n");

extern char sound_handler[];

/**
 * Fill a buffer
 *
 * Runs in the interrupt. The channels take turns in the buffer.
 *
 * \param[out] buffer Start of the buffer.
 * \param[in]  end    End of it.
 */
__attribute__((used)) void sound_fill(u8 *buffer, const u8 *end)
{
  int        i;        /* channel */
  channel_t *channel;  /* the same */
  const u8  *bytes;    /* its sample */
  u32        position; /* in the sample */
  u32        limit;    /* end of the sample */
  u32        step;     /* for each byte of output */
  u8        *p;        /* byte to write */

  memset(buffer, 0, end - buffer);
  for (i = 0; i < CHANNELS; i++)
  {
    channel = (channel_t *)&channels[i];
    limit   = channel->end;
    if (limit == 0)
      continue;
    bytes    = channel->bytes;
    position = channel->position;
    step     = channel->step;
    for (p = buffer + i; p < end; p += CHANNELS)
    {
      *p        = bytes[position >> 16];
      position += step;
      if (position >= limit)
      {
        step = channel->next_step;
        if (step == 0)
        {
          channel->end = 0;
          break;
        }
        position -= limit;
      }
    }
    channel->position = position;
    channel->step     = step;
  }
}

/**
 * Configure the sound system
 *
 * Calls Sound_Configure. Zeroes leave things as they are.
 *
 * \param[in]  wanted   New configuration.
 * \param[out] previous What it was.
 */
static void configure(const configuration_t *wanted, configuration_t *previous)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  memcpy(&regs, wanted, sizeof(*wanted));
  SWI(Sound_Configure, &regs);
  memcpy(previous, &regs, sizeof(*previous));
}

/**
 * Turn the sound system on or off
 *
 * Calls Sound_Enable.
 *
 * \param[in] state 1 for off, 2 for on.
 *
 * \return          Old state.
 */
static int enable(int state)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = state;
  SWI(Sound_Enable, &regs);
  return regs.r[0];
}

/**
 * Set the stereo position of a channel
 *
 * Calls Sound_Stereo.
 *
 * \param[in] channel  Channel, from 1.
 * \param[in] position -127 for left to 127 for right.
 *
 * \return             Old position.
 */
static int set_stereo(int channel, int position)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = channel;
  regs.r[1] = position;
  SWI(Sound_Stereo, &regs);
  return regs.r[1];
}

/**
 * Get a sample ready
 *
 * Converts its bytes in place.
 *
 * \param[in,out] data   The game's data.
 * \param[in]     number SCR_SAMPLE_* sound.
 */
static void prepare_sample(u8 *data, int number)
{
  scr_sample_t sample;   /* what the game says of it */
  int          i;        /* value, then byte of the sample */
  swi_regs     regs;     /* registers */
  u8           log[256]; /* each value in VIDC's format */
  u8          *bytes;    /* the sample */

  scr_get_sample(data, number, &sample);
  memset(&regs, 0, sizeof(regs));
  for (i = 0; i < 256; i++)
  {
    regs.r[0] = (i - 128) * sample.volume * AMPLITUDE_SCALE;
    SWI(Sound_SoundLog, &regs);
    log[i] = regs.r[0];
  }
  bytes = data + sample.start;
  for (i = 0; i < sample.length; i++)
    bytes[i] = log[bytes[i]];

  samples[number].bytes  = bytes;
  samples[number].end    = sample.length * ONE;
  samples[number].step   = SAMPLE_STEP / sample.period;
  sample_channel[number] = sample.channel;
}

/* ----------------------------------------------------------------------- */

/**
 * Take over the sound system
 *
 * Converts the samples, then puts our handler in place of the system's.
 *
 * \param[in,out] data The game's data, whose samples change to VIDC's format.
 */
void sound_start(u8 *data)
{
  int             i;      /* sample, then channel */
  configuration_t wanted; /* ours */

  for (i = 0; i < SCR_SAMPLES; i++)
    prepare_sample(data, i);

  memset(&wanted, 0, sizeof(wanted));
  configure(&wanted, &old);
  if (old.handler == NULL)
    return; /* there is no sound system */
  memcpy(handler, old.handler, sizeof(handler));
  handler[0] = (int)sound_handler;

  for (i = 0; i < CHANNELS; i++)
    old_image[i] = set_stereo(i + 1, CENTRE);
  wanted.channels = CHANNELS;
  wanted.length   = OUTPUT_LENGTH;
  wanted.period   = OUTPUT_PERIOD;
  wanted.handler  = handler;
  configure(&wanted, &wanted);
  old_state = enable(2);
}

/**
 * Give back the sound system
 *
 * Puts back all that sound_start() changed.
 */
void sound_finish(void)
{
  configuration_t ours; /* not needed any more */
  int             i;    /* channel */

  if (old.handler == NULL)
    return;
  sound_silence();
  configure(&old, &ours);
  for (i = 0; i < CHANNELS; i++)
    set_stereo(i + 1, old_image[i]);
  enable(old_state);
}

/**
 * Play a sample from its start
 *
 * Takes the place of any other sample in its channel. The engine repeats.
 *
 * \param[in] number SCR_SAMPLE_* sound.
 */
void sound_play(int number)
{
  volatile channel_t *channel;   /* where it plays */
  const channel_t    *sample;    /* what to play */
  int                 is_engine; /* it repeats */

  channel            = &channels[sample_channel[number]];
  sample             = &samples[number];
  is_engine          = number == SCR_SAMPLE_ENGINE;
  channel->end       = 0; /* the interrupt leaves it alone until it is ready */
  channel->bytes     = sample->bytes;
  channel->position  = 0;
  channel->step      = is_engine ? engine_step : sample->step;
  channel->next_step = is_engine ? engine_step : 0;
  channel->end       = sample->end;
}

/**
 * disableAudio: Stop all sounds
 *
 * The engine is silent until it is played again.
 */
void sound_silence(void)
{
  int i; /* channel */

  for (i = 0; i < CHANNELS; i++)
    channels[i].end = 0;
}

/**
 * Change the pitch of the engine
 *
 * It changes when the sample next repeats, as on the Amiga.
 *
 * \param[in] period Period, as from scr_engine_period().
 */
void sound_set_engine(int period)
{
  engine_step           = ENGINE_STEP / (u32)period;
  channels[0].next_step = engine_step;
}
