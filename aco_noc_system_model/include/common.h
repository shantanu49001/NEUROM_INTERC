#ifndef ACO_NOC_COMMON_H
#define ACO_NOC_COMMON_H

#include <stdint.h>
#include <string.h>

/* Compile-time hardware envelope. Runtime mesh dimensions may be smaller. */
#define MAX_MESH_DIM 16
#define MAX_MESH_ROUTERS (MAX_MESH_DIM * MAX_MESH_DIM)
#define MAX_FIFO_DEPTH 64
#define INPUT_COUNT 5
#define OUTPUT_COUNT 5
#define HOP_HIST_BINS 64
#define MAX_SCHEDULE_EVENTS 32
#define MAX_PATH_LEN 260

/* Port order is kept stable because it is also used in VCD/CSV reports. */
typedef enum {
    PORT_NORTH = 0,
    PORT_SOUTH = 1,
    PORT_EAST = 2,
    PORT_WEST = 3,
    PORT_LOCAL = 4,
    PORT_NONE = 7
} Port;

typedef enum {
    TRAFFIC_SINGLE = 0,
    TRAFFIC_UNIFORM = 1,
    TRAFFIC_HOTSPOT = 2,
    TRAFFIC_BURSTY = 3,
    TRAFFIC_MOVING_HOTSPOT = 4
} TrafficPattern;

static inline int port_is_directional(Port p)
{
    return p >= PORT_NORTH && p <= PORT_WEST;
}

static inline Port port_opposite(Port p)
{
    switch (p) {
        case PORT_NORTH: return PORT_SOUTH;
        case PORT_SOUTH: return PORT_NORTH;
        case PORT_EAST:  return PORT_WEST;
        case PORT_WEST:  return PORT_EAST;
        default:         return PORT_NONE;
    }
}

static inline const char *port_name(Port p)
{
    switch (p) {
        case PORT_NORTH: return "N";
        case PORT_SOUTH: return "S";
        case PORT_EAST:  return "E";
        case PORT_WEST:  return "W";
        case PORT_LOCAL: return "LOCAL";
        default:         return "NONE";
    }
}

static inline const char *traffic_name(TrafficPattern p)
{
    switch (p) {
        case TRAFFIC_SINGLE:         return "single";
        case TRAFFIC_UNIFORM:        return "uniform";
        case TRAFFIC_HOTSPOT:        return "hotspot";
        case TRAFFIC_BURSTY:         return "bursty";
        case TRAFFIC_MOVING_HOTSPOT: return "moving_hotspot";
        default:                     return "unknown";
    }
}

static inline int traffic_from_name(const char *s, TrafficPattern *out)
{
    if (!s || !out) return 0;
    if (strcmp(s, "single") == 0) *out = TRAFFIC_SINGLE;
    else if (strcmp(s, "uniform") == 0) *out = TRAFFIC_UNIFORM;
    else if (strcmp(s, "hotspot") == 0) *out = TRAFFIC_HOTSPOT;
    else if (strcmp(s, "bursty") == 0) *out = TRAFFIC_BURSTY;
    else if (strcmp(s, "moving_hotspot") == 0) *out = TRAFFIC_MOVING_HOTSPOT;
    else return 0;
    return 1;
}

#endif
