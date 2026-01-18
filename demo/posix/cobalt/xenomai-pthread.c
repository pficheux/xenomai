/* 
 * Basic Xenomai test (POSIX)
 */

#include <sys/time.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <getopt.h>
#include <time.h>
#include <pthread.h>
#include <fcntl.h>
#include <libgen.h>

#include <boilerplate/ancillaries.h>

pthread_t thid_square;

#define PERIOD          1000000 // 1 ms

unsigned long period_ns = 0;
int loop_prt = 100;             /* print every 100 loops */ 
unsigned int test_loops = 0;    /* outer loop count */
int ntest = 0, ntest_max = 0;
int quiet = 0;

/* the struct timespec consists of nanoseconds
 * and seconds. if the nanoseconds are getting
 * bigger than 1000000000 (= 1 second) the
 * variable containing seconds has to be
 * incremented and the nanoseconds decremented
 * by 1000000000.
 */
#define NSEC_PER_SEC    1000000000

static inline void tsnorm(struct timespec *ts)
{
   while (ts->tv_nsec >= NSEC_PER_SEC) {
      ts->tv_nsec -= NSEC_PER_SEC;
      ts->tv_sec++;
   }
}

/* Thread function*/
static void *thread_square (void *dummy)
{
  struct timespec ts, tr;
  time_t t = 0, told = 0, jitter;
  static time_t jitter_max = 0, jitter_avg = 0;

  clock_gettime(CLOCK_REALTIME, &ts);
  ts.tv_sec++;

  /* Main loop */
  for (;;)
    {
      // Absolute wait
      if (clock_nanosleep(CLOCK_REALTIME, TIMER_ABSTIME, &ts, NULL)) {
	perror ("clock_nanosleep");
	exit (1);
      }

      // wait period_ns
      ts.tv_nsec += period_ns;
      tsnorm (&ts);

      /* old_time <-- current_time */
      told = t;

      /* get current time */
      clock_gettime (CLOCK_REALTIME, &tr);
      t = (tr.tv_sec * 1000000000) + tr.tv_nsec;    

      // Calculate jitter + display
      jitter = abs(t - told - period_ns);
      jitter_avg += jitter;
      if (test_loops && (jitter > jitter_max))
	jitter_max = jitter;
  
      if (test_loops && !(test_loops % loop_prt)) {
	jitter_avg /= loop_prt;
	if (!quiet)
#ifdef __arm64__
	  printf ("Loop= %d sec= %lld nsec= %ld delta= %lld ns jitter (ns) current= %lld avg= %lld max= %lld\n", test_loops,  tr.tv_sec, tr.tv_nsec, t-told, jitter, jitter_avg, jitter_max);
#else
	printf ("Loop= %d sec= %ld nsec= %ld delta= %ld ns jitter (ns) current= %ld avg= %ld max= %ld\n", test_loops,  tr.tv_sec, tr.tv_nsec, t-told, jitter, jitter_avg, jitter_max);
#endif

	jitter_avg = 0;

	if (++ntest == ntest_max) {
	  printf ("Normal exiting.\n");
	  exit (0);
	}
      }

      test_loops++;
    }
}

static void cleanup_upon_sig(int sig __attribute__((unused)))
{
  printf ("Got SIGINT, exiting !\n");

  pthread_cancel (thid_square);
  pthread_join (thid_square, NULL);
  
  exit(0);
}

static void usage (char *s)
{
  fprintf (stderr, "Usage: %s [-p period (ns)][-n loops][-q]\n", s);
  exit (1);
}

int main (int ac, char **av)
{
  int err;
  char *cp, *progname = (char*)basename(av[0]);
  struct sched_param param_square = { .sched_priority = 99 };
  pthread_attr_t thattr_square;

  period_ns = PERIOD; /* ns */

  signal(SIGINT, cleanup_upon_sig);
  signal(SIGTERM, cleanup_upon_sig);
  signal(SIGHUP, cleanup_upon_sig);
  signal(SIGALRM, cleanup_upon_sig);

  while (--ac) {
    if ((cp = *++av) == NULL)
      break;
    if (*cp == '-' && *++cp) {
      switch(*cp) {
      case 'p' :
	period_ns = (unsigned long)atoi(*++av); break;

      case 'n' :
	ntest_max = (unsigned long)atoi(*++av); break;

      case 'q' :
	quiet = 1; break;

      default: 
	usage(progname);
	break;
      }
    }
    else
      break;
  }

  // Display every 2 sec
  loop_prt = 2000000000 / period_ns;
  
  printf ("Using period %ld ns\n", period_ns);
  if (ntest_max)
    printf ("Exiting after %d loops\n", ntest_max);

  // Thread attributes
  pthread_attr_init(&thattr_square);

  // Joinable 
  pthread_attr_setdetachstate(&thattr_square, PTHREAD_CREATE_JOINABLE);

  // Priority, set priority to 99
  pthread_attr_setinheritsched(&thattr_square, PTHREAD_EXPLICIT_SCHED);
  pthread_attr_setschedpolicy(&thattr_square, SCHED_FIFO);
  pthread_attr_setschedparam(&thattr_square, &param_square);

  // Create thread 
  err = pthread_create(&thid_square, &thattr_square, &thread_square, NULL);

  if (err)
    {
      fprintf(stderr,"square: failed to create square thread, code %d\n",err);
      return 0;
    }

  pause();

  return 0;
}
