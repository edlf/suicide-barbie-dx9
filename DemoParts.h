#ifndef DEMO_PARTS_H_
#define DEMO_PARTS_H_

// The parts of the demo and where they start, from the timeline in TestDemo.cpp (seconds, then hundredths):
// for naming the part playing and for jumping to one, on PC and on the Xbox.

namespace demo_parts
{
  struct Part
  {
    char const* name;
    double time;
  };

  inline Part const* parts()
  {
    static Part const list[] = {
      { "Walk",          0.00 },
      { "Logo",         23.05 },
      { "Flower",       35.71 },
      { "Spiral",       50.00 },
      { "Phone",        61.46 },
      { "Text",         92.18 },
      { "Jealousy",    115.22 },
      { "Beer",        122.90 },
      { "Garlic",      137.75 },
      { "Blender",     153.63 },
      { "Reload",      184.34 },
      { "M16",         196.94 },
      { "Bullets",     207.38 },
      { "Window",      241.94 },
      { "Ending",      250.20 },
    };
    return list;
  }

  unsigned const Count = 15;

  // the part playing at the time
  inline unsigned partAt(double time)
  {
    unsigned part = 0;
    while(part + 1 < Count && parts()[part + 1].time <= time)
      ++part;
    return part;
  }
}

#endif // DEMO_PARTS_H_
