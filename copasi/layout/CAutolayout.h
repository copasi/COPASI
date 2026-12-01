// Copyright (C) 2026 by Pedro Mendes, Rector and Visitors of the
// University of Virginia, University of Heidelberg, and University
// of Connecticut School of Medicine.
// All rights reserved.

#ifndef COPASI_CAutolayout_H
#define COPASI_CAutolayout_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class CDataModel;
class CLayout;

struct CAutolayoutNumber
{
  bool present = false;
  double value = 0.0;
};

struct CAutolayoutGlyphGeometry
{
  bool hasPosition = false;
  bool hasDimensions = false;
  CAutolayoutNumber x;
  CAutolayoutNumber y;
  CAutolayoutNumber z;
  CAutolayoutNumber width;
  CAutolayoutNumber height;
  CAutolayoutNumber depth;
  bool hasLocked = false;
  bool locked = false;
};

struct CAutolayoutOptions
{
  std::string name;
  bool hasName = false;

  std::string idScheme = "name";

  bool hasSeed = false;
  std::uint64_t seed = 0;

  int maxIterations = 1000;
  double tolerance = 1e-9;

  bool hasRenderStyle = false;
  std::string renderStyle;

  bool hasCanvas = false;
  CAutolayoutNumber canvasWidth;
  CAutolayoutNumber canvasHeight;
  CAutolayoutNumber canvasDepth;

  bool hasCompartments = false;
  bool hasReactions = false;
  bool hasSpecies = false;
  bool hasSideSpecies = false;
  std::vector<std::string> compartments;
  std::vector<std::string> reactions;
  std::vector<std::string> species;
  std::vector<std::string> sideSpecies;

  std::map<std::string, CAutolayoutGlyphGeometry> compartmentGeometry;
  std::map<std::string, CAutolayoutGlyphGeometry> speciesGeometry;
  std::map<std::string, CAutolayoutGlyphGeometry> reactionGeometry;

  std::map<std::string, double> parameters;
};

class CAutolayout
{
public:
  static bool readOptions(const std::string& optionsJson, CAutolayoutOptions& options);

  static CLayout* create(CDataModel& dataModel, const CAutolayoutOptions& options);

  static bool apply(CLayout& layout, const CAutolayoutOptions& options);

private:
  CAutolayout();
};

#endif // COPASI_CAutolayout_H
