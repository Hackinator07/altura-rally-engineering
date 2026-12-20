/* sim_route.h — Altura Rally Computer, simulator variant (-DALTURA_SIM, generated folder
   altura_rally_ubx_crowpanel_M9N_35_sim). Feeds the GPX logger a scripted drive on a virtual
   clock, so the v1.0.64 decider (launch, stop marks, segment breaks, the 15 min file split and
   the TRIP-0 stage marks) can be exercised on the bench, writing real files to the real card.
   Compiled only under ALTURA_SIM; the production firmware never sees any of it. */
#pragma once
#if defined(ALTURA_SIM) && defined(ALTURA_GPX_LOGGER)
void simRouteBegin(void);        /* starts the sim task; call after gpxLoggerBegin() */
bool simRouteRunning(void);
const char *simRouteLeg(void);   /* name of the leg being driven, for the screen / Serial */
#endif
