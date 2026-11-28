#include <stdlib.h>
#include <time.h>
#ifdef WIN32
#include <windows.h>
#endif

#include "config.h"
#include "network.h"
#include "simulation.h"
#include "display.h"

void millisleep(int millis)
{
   #ifndef _WIN32
   struct timespec ts;
   ts.tv_sec = millis / 1000;
   ts.tv_nsec = (millis % 1000) * 1000000;
   nanosleep(&ts, NULL);
   #else
   Sleep(millis);
   #endif
}

static long long microtime(void)
{
   #ifndef _WIN32
   struct timespec ts;
   clock_gettime(CLOCK_MONOTONIC, &ts);
   return ts.tv_sec * 1000000LL + ts.tv_nsec / 1000;
   #else
   LARGE_INTEGER freq, count;
   QueryPerformanceFrequency(&freq);
   QueryPerformanceCounter(&count);
   return count.QuadPart / freq.QuadPart * 1000000LL + count.QuadPart % freq.QuadPart * 1000000LL / freq.QuadPart;
   #endif
}

/* Wall-clock pacing (option 'wallclock 1'): run simulation steps at 60 Hz on a
   monotonic clock, then render once. For systems where vsync isn't a reliable
   60 Hz clock (e.g. macOS stops blocking on swap for hidden windows). */
static void wallclockStep(long long* nextStep)
{
   const long long stepTime = 1000000 / 60;
   const int maxSteps = 5;
   long long now = microtime();
   int steps;

   if(now < *nextStep)
   {
      millisleep((*nextStep - now + 999) / 1000);
      return;
   }
   steps = (now - *nextStep) / stepTime + 1;
   if(steps > maxSteps)
   {
      /* stalled (window drag, system sleep): drop the backlog instead of fast-forwarding */
      steps = 1;
      *nextStep = now;
   }
   *nextStep += steps * stepTime;

   while(steps--)
   {
      stepNetwork();
      stepSimulation();
   }
   stepDisplay();
}

int main(int argc, char** argv)
{
   int i = 0;
   long long nextStep = 0;

   srand(time(0));
   config(&argc, argv);

   initNetwork();
   initSimulation();
   initDisplay(&argc, argv);

   for(;;)
   {
      if(conf.wallclock && !conf.fastmode && conf.throttle == 0)
      {
         wallclockStep(&nextStep);
         continue;
      }

      stepNetwork();
      stepSimulation();
      if(conf.fastmode)
      {
         i++;
         i %= 100;
         if(i != 0) continue;
      }
      stepDisplay();
      
      if(conf.throttle > 0)
      {
         millisleep(conf.throttle);
      }
   };

   return 0;
}
