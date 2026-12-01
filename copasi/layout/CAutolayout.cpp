// Copyright (C) 2026 by Pedro Mendes, Rector and Visitors of the
// University of Virginia, University of Heidelberg, and University
// of Connecticut School of Medicine.
// All rights reserved.

#include <climits>
#include <cmath>
#include <cstdint>
#include <functional>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "copasi/layout/CAutolayout.h"
#include "copasi/layout/CCopasiSpringLayout.h"
#include "copasi/layout/CLayout.h"
#include "copasi/layout/CLayoutEngine.h"
#include "copasi/layout/CListOfLayouts.h"
#include "copasi/layout/CLDefaultStyles.h"
#include "copasi/CopasiDataModel/CDataModel.h"
#include "copasi/utilities/CCopasiMessage.h"
#include "copasi/model/CModel.h"
#include "copasi/model/CCompartment.h"
#include "copasi/model/CMetab.h"
#include "copasi/model/CReaction.h"
#include "copasi/utilities/json.hpp"

namespace
{

bool isBlank(const std::string& text)
{
  for (size_t i = 0; i < text.size(); ++i)
    {
      const char c = text[i];

      if (c != ' ' && c != '\t' && c != '\n' && c != '\r')
        return false;
    }

  return true;
}

bool readStringArray(const nlohmann::json& value, std::vector<std::string>& out)
{
  if (!value.is_array())
    return false;

  for (nlohmann::json::const_iterator it = value.begin(); it != value.end(); ++it)
    {
      if (!it->is_string())
        return false;

      out.push_back(it->get<std::string>());
    }

  return true;
}

bool readComponent(const nlohmann::json& object,
                   const char* key,
                   CAutolayoutNumber& component)
{
  if (!object.contains(key))
    return true;

  const nlohmann::json& value = object.at(key);

  if (!value.is_number())
    return false;

  const double number = value.get<double>();

  if (!std::isfinite(number))
    return false;

  component.present = true;
  component.value = number;
  return true;
}

bool knownPointKey(const std::string& key)
{
  return key == "x" || key == "y" || key == "z";
}

bool knownSizeKey(const std::string& key)
{
  return key == "width" || key == "height" || key == "depth";
}

bool keysAreKnown(const nlohmann::json& object, bool (*known)(const std::string&))
{
  for (nlohmann::json::const_iterator it = object.begin(); it != object.end(); ++it)
    {
      if (!known(it.key()))
        return false;
    }

  return true;
}

bool readPoint(const nlohmann::json& value, CAutolayoutGlyphGeometry& glyph)
{
  if (!value.is_object() || !keysAreKnown(value, knownPointKey))
    return false;

  glyph.hasPosition = true;
  return readComponent(value, "x", glyph.x)
         && readComponent(value, "y", glyph.y)
         && readComponent(value, "z", glyph.z);
}

bool readSize(const nlohmann::json& value,
              CAutolayoutNumber& width,
              CAutolayoutNumber& height,
              CAutolayoutNumber& depth)
{
  if (!value.is_object() || !keysAreKnown(value, knownSizeKey))
    return false;

  return readComponent(value, "width", width)
         && readComponent(value, "height", height)
         && readComponent(value, "depth", depth);
}

bool readGlyph(const nlohmann::json& value, CAutolayoutGlyphGeometry& glyph)
{
  if (!value.is_object())
    return false;

  for (nlohmann::json::const_iterator it = value.begin(); it != value.end(); ++it)
    {
      if (it.key() != "position" && it.key() != "dimensions" && it.key() != "locked")
        return false;
    }

  if (value.contains("locked"))
    {
      const nlohmann::json& locked = value.at("locked");

      if (!locked.is_boolean())
        return false;

      glyph.hasLocked = true;
      glyph.locked = locked.get<bool>();
    }

  if (value.contains("position") && !readPoint(value.at("position"), glyph))
    return false;

  if (value.contains("dimensions"))
    {
      glyph.hasDimensions = true;

      if (!readSize(value.at("dimensions"), glyph.width, glyph.height, glyph.depth))
        return false;
    }

  return true;
}

bool readGeometryMap(const nlohmann::json& value,
                     std::map<std::string, CAutolayoutGlyphGeometry>& out)
{
  if (!value.is_object())
    return false;

  for (nlohmann::json::const_iterator it = value.begin(); it != value.end(); ++it)
    {
      CAutolayoutGlyphGeometry glyph;

      if (!readGlyph(*it, glyph))
        return false;

      out[it.key()] = glyph;
    }

  return true;
}

bool readNonNegativeInteger(const nlohmann::json& value, std::uint64_t& out)
{
  if (!value.is_number())
    return false;

  const double number = value.get<double>();

  if (!std::isfinite(number) || number < 0.0 || std::floor(number) != number)
    return false;

  if (number > static_cast<double>(UINT64_MAX))
    return false;

  out = static_cast<std::uint64_t>(number);
  return true;
}

bool readParameters(const nlohmann::json& value, std::map<std::string, double>& out)
{
  if (!value.is_object())
    return false;

  const CCopasiSpringLayout::Parameters defaults;

  for (nlohmann::json::const_iterator it = value.begin(); it != value.end(); ++it)
    {
      if (!it->is_number())
        return false;

      const double number = it->get<double>();

      if (!std::isfinite(number))
        return false;

      bool found = false;

      for (size_t i = 0; i < defaults.names.size(); ++i)
        {
          if (defaults.names[i] != it.key())
            continue;

          found = true;

          if (number < defaults.min[i] || number > defaults.max[i])
            return false;

          break;
        }

      if (!found)
        return false;

      out[it.key()] = number;
    }

  return true;
}

} // namespace

bool CAutolayout::readOptions(const std::string& optionsJson, CAutolayoutOptions& options)
{
  options = CAutolayoutOptions();

  if (isBlank(optionsJson))
    return true;

  const nlohmann::json parsed = nlohmann::json::parse(optionsJson, nullptr, false);

  if (parsed.is_discarded() || !parsed.is_object())
    return false;

  if (parsed.contains("name"))
    {
      if (!parsed["name"].is_string())
        return false;

      options.hasName = true;
      options.name = parsed["name"].get<std::string>();
    }

  if (parsed.contains("id_scheme"))
    {
      if (!parsed["id_scheme"].is_string())
        return false;

      options.idScheme = parsed["id_scheme"].get<std::string>();

      if (options.idScheme != "name" && options.idScheme != "sbml_id")
        return false;
    }

  if (parsed.contains("seed"))
    {
      std::uint64_t seed = 0;

      if (!readNonNegativeInteger(parsed["seed"], seed))
        return false;

      options.hasSeed = true;
      options.seed = seed;
    }

  if (parsed.contains("max_iterations"))
    {
      std::uint64_t iterations = 0;

      if (!readNonNegativeInteger(parsed["max_iterations"], iterations))
        return false;

      if (iterations > static_cast<std::uint64_t>(INT_MAX))
        return false;

      options.maxIterations = static_cast<int>(iterations);
    }

  if (parsed.contains("tolerance"))
    {
      if (!parsed["tolerance"].is_number())
        return false;

      const double tolerance = parsed["tolerance"].get<double>();

      if (!std::isfinite(tolerance) || tolerance < 0.0)
        return false;

      options.tolerance = tolerance;
    }

  if (parsed.contains("render_style"))
    {
      if (!parsed["render_style"].is_string())
        return false;

      options.hasRenderStyle = true;
      options.renderStyle = parsed["render_style"].get<std::string>();
    }

  if (parsed.contains("dimensions"))
    {
      options.hasCanvas = true;

      if (!readSize(parsed["dimensions"],
                    options.canvasWidth,
                    options.canvasHeight,
                    options.canvasDepth))
        return false;
    }

  if (parsed.contains("compartments")
      && !readStringArray(parsed["compartments"], options.compartments))
    return false;

  if (parsed.contains("reactions")
      && !readStringArray(parsed["reactions"], options.reactions))
    return false;

  if (parsed.contains("species")
      && !readStringArray(parsed["species"], options.species))
    return false;

  if (parsed.contains("side_species")
      && !readStringArray(parsed["side_species"], options.sideSpecies))
    return false;

  options.hasCompartments = parsed.contains("compartments");
  options.hasReactions = parsed.contains("reactions");
  options.hasSpecies = parsed.contains("species");
  options.hasSideSpecies = parsed.contains("side_species");

  if (parsed.contains("geometry"))
    {
      const nlohmann::json& geometry = parsed["geometry"];

      if (!geometry.is_object())
        return false;

      for (nlohmann::json::const_iterator it = geometry.begin(); it != geometry.end(); ++it)
        {
          if (it.key() != "compartments" && it.key() != "species" && it.key() != "reactions")
            return false;
        }

      if (geometry.contains("compartments")
          && !readGeometryMap(geometry["compartments"], options.compartmentGeometry))
        return false;

      if (geometry.contains("species")
          && !readGeometryMap(geometry["species"], options.speciesGeometry))
        return false;

      if (geometry.contains("reactions")
          && !readGeometryMap(geometry["reactions"], options.reactionGeometry))
        return false;
    }

  if (parsed.contains("parameters")
      && !readParameters(parsed["parameters"], options.parameters))
    return false;

  return true;
}

namespace
{

void applyParameters(CCopasiSpringLayout::Parameters& parameters, const CAutolayoutOptions& options)
{
  for (std::map<std::string, double>::const_iterator it = options.parameters.begin();
       it != options.parameters.end();
       ++it)
    {
      for (size_t i = 0; i < parameters.names.size(); ++i)
        {
          if (parameters.names[i] == it->first)
            parameters.values[i] = it->second;
        }
    }
}

bool layoutNameExists(const CListOfLayouts& layouts, const std::string& name)
{
  for (size_t i = 0; i < layouts.size(); ++i)
    {
      if (layouts[i].getObjectName() == name)
        return true;
    }

  return false;
}

std::string uniqueLayoutName(const CListOfLayouts& layouts, const CAutolayoutOptions& options)
{
  const std::string base = options.hasName ? options.name : "COPASI autolayout";

  if (!layoutNameExists(layouts, base))
    return base;

  for (int index = 1;; ++index)
    {
      const std::string candidate = base + " " + std::to_string(index);

      if (!layoutNameExists(layouts, candidate))
        return candidate;
    }
}

bool runSolver(CLayout* layout,
               CCopasiSpringLayout::Parameters& parameters,
               const CAutolayoutOptions& options)
{
  CCopasiSpringLayout view(layout, &parameters);

  if (options.maxIterations > 0)
    {
      if (!view.createVariables())
        return false;

      // Locked glyphs add no variables. With nothing free to move, skip the
      // engine as if max_iterations were 0.
      if (view.getNumVariables() > 0)
        {
          CLayoutEngine engine(&view, false);
          double previous = -1.0;

          for (int step = 0; step < options.maxIterations; ++step)
            {
              const double potential = engine.step();

              if (potential == 0.0
                  || std::fabs((potential - previous) / potential) < options.tolerance)
                break;

              previous = potential;
            }
        }
    }

  // do not move the layout to the origin.
  view.finalizeState(false);
  CCopasiSpringLayout::placeTextGlyphs(layout);
  return true;
}

} // namespace

namespace
{

bool sameId(const std::string& scheme,
            const std::string& objectName,
            const std::string& sbmlId,
            const std::string& requested)
{
  if (scheme == "sbml_id")
    return !sbmlId.empty() && sbmlId == requested;

  return objectName == requested;
}

void reportName(const char* kind, const std::string& name, bool ambiguous)
{
  if (ambiguous)
    CCopasiMessage(CCopasiMessage::WARNING, "Autolayout: ambiguous %s '%s'.", kind, name.c_str());
  else
    CCopasiMessage(CCopasiMessage::WARNING, "Autolayout: unknown %s '%s'.", kind, name.c_str());
}

const CMetab* findMetab(CModel& model, const std::string& scheme, const std::string& requested, bool& ambiguous)
{
  const CMetab* found = NULL;
  size_t count = 0;

  for (size_t i = 0; i < model.getMetabolites().size(); ++i)
    {
      const CMetab& metab = model.getMetabolites()[i];

      if (!sameId(scheme, metab.getObjectName(), metab.getSBMLId(), requested))
        continue;

      found = &metab;
      ++count;
    }

  ambiguous = count > 1;
  return count == 1 ? found : NULL;
}

const CCompartment* findCompartment(CModel& model, const std::string& scheme, const std::string& requested, bool& ambiguous)
{
  const CCompartment* found = NULL;
  size_t count = 0;

  for (size_t i = 0; i < model.getCompartments().size(); ++i)
    {
      const CCompartment& compartment = model.getCompartments()[i];

      if (!sameId(scheme, compartment.getObjectName(), compartment.getSBMLId(), requested))
        continue;

      found = &compartment;
      ++count;
    }

  ambiguous = count > 1;
  return count == 1 ? found : NULL;
}

const CReaction* findReaction(CModel& model, const std::string& scheme, const std::string& requested, bool& ambiguous)
{
  const CReaction* found = NULL;
  size_t count = 0;

  for (size_t i = 0; i < model.getReactions().size(); ++i)
    {
      const CReaction& reaction = model.getReactions()[i];

      if (!sameId(scheme, reaction.getObjectName(), reaction.getSBMLId(), requested))
        continue;

      found = &reaction;
      ++count;
    }

  ambiguous = count > 1;
  return count == 1 ? found : NULL;
}

// The objects of one kind selected for createLayout, in the order they were
// first added. createLayout builds glyphs in this order, so it is what makes
// a seeded layout reproducible. Adding an object twice keeps the first place.
template <class Object>
struct SelectionList
{
  std::vector<const Object*> items;
  std::set<const Object*> members;

  void insert(const Object* pObject)
  {
    if (members.insert(pObject).second)
      items.push_back(pObject);
  }

  bool contains(const Object* pObject) const
  {
    return members.count(pObject) != 0;
  }

  bool empty() const
  {
    return items.empty();
  }
};

void addMetabs(CModel& model,
               const std::vector<std::string>& names,
               const std::string& scheme,
               SelectionList<CMetab>& out)
{
  for (size_t i = 0; i < names.size(); ++i)
    {
      bool ambiguous = false;
      const CMetab* metab = findMetab(model, scheme, names[i], ambiguous);

      if (metab == NULL)
        {
          reportName("species", names[i], ambiguous);
          continue;
        }

      out.insert(metab);
    }
}

struct ResolvedSelection
{
  SelectionList<CCompartment> compartments;
  SelectionList<CReaction> reactions;
  SelectionList<CMetab> metabs;
  SelectionList<CMetab> sideMetabs;
};

bool resolveSelection(CModel& model, const CAutolayoutOptions& options, ResolvedSelection& out)
{
  if (options.hasSideSpecies)
    addMetabs(model, options.sideSpecies, options.idScheme, out.sideMetabs);

  if (options.hasSpecies)
    {
      SelectionList<CMetab> requested;
      addMetabs(model, options.species, options.idScheme, requested);

      for (size_t i = 0; i < requested.items.size(); ++i)
        {
          if (!out.sideMetabs.contains(requested.items[i]))
            out.metabs.insert(requested.items[i]);
        }
    }
  else
    {
      for (size_t i = 0; i < model.getMetabolites().size(); ++i)
        {
          const CMetab* metab = &model.getMetabolites()[i];

          if (!out.sideMetabs.contains(metab))
            out.metabs.insert(metab);
        }
    }

  for (std::map<std::string, CAutolayoutGlyphGeometry>::const_iterator it = options.speciesGeometry.begin();
       it != options.speciesGeometry.end();
       ++it)
    {
      bool ambiguous = false;
      const CMetab* metab = findMetab(model, options.idScheme, it->first, ambiguous);

      if (metab == NULL)
        {
          reportName("species", it->first, ambiguous);
          continue;
        }

      if (!out.sideMetabs.contains(metab))
        out.metabs.insert(metab);
    }

  if (options.hasReactions)
    {
      for (size_t i = 0; i < options.reactions.size(); ++i)
        {
          bool ambiguous = false;
          const CReaction* reaction = findReaction(model, options.idScheme, options.reactions[i], ambiguous);

          if (reaction == NULL)
            {
              reportName("reaction", options.reactions[i], ambiguous);
              continue;
            }

          out.reactions.insert(reaction);
        }
    }
  else
    {
      for (size_t i = 0; i < model.getReactions().size(); ++i)
        out.reactions.insert(&model.getReactions()[i]);
    }

  for (std::map<std::string, CAutolayoutGlyphGeometry>::const_iterator it = options.reactionGeometry.begin();
       it != options.reactionGeometry.end();
       ++it)
    {
      bool ambiguous = false;
      const CReaction* reaction = findReaction(model, options.idScheme, it->first, ambiguous);

      if (reaction == NULL)
        {
          reportName("reaction", it->first, ambiguous);
          continue;
        }

      out.reactions.insert(reaction);
    }

  if (options.hasCompartments)
    {
      for (size_t i = 0; i < options.compartments.size(); ++i)
        {
          bool ambiguous = false;
          const CCompartment* compartment = findCompartment(model, options.idScheme, options.compartments[i], ambiguous);

          if (compartment == NULL)
            {
              reportName("compartment", options.compartments[i], ambiguous);
              continue;
            }

          out.compartments.insert(compartment);
        }
    }
  else
    {
      // The compartments of the included species, in model order.
      std::set<const CCompartment*> used;

      for (size_t i = 0; i < out.metabs.items.size(); ++i)
        used.insert(out.metabs.items[i]->getCompartment());

      for (size_t i = 0; i < out.sideMetabs.items.size(); ++i)
        used.insert(out.sideMetabs.items[i]->getCompartment());

      for (size_t i = 0; i < model.getCompartments().size(); ++i)
        {
          const CCompartment* compartment = &model.getCompartments()[i];

          if (used.count(compartment) != 0)
            out.compartments.insert(compartment);
        }
    }

  for (std::map<std::string, CAutolayoutGlyphGeometry>::const_iterator it = options.compartmentGeometry.begin();
       it != options.compartmentGeometry.end();
       ++it)
    {
      bool ambiguous = false;
      const CCompartment* compartment = findCompartment(model, options.idScheme, it->first, ambiguous);

      if (compartment == NULL)
        {
          reportName("compartment", it->first, ambiguous);
          continue;
        }

      out.compartments.insert(compartment);
    }

  return !out.metabs.empty() || !out.reactions.empty();
}

void applyGlyphGeometry(CLGraphicalObject& glyph, const CAutolayoutGlyphGeometry& geometry)
{
  CLBoundingBox& box = glyph.getBoundingBox();

  if (geometry.x.present)
    box.getPosition().setX(geometry.x.value);

  if (geometry.y.present)
    box.getPosition().setY(geometry.y.value);

  if (geometry.z.present)
    box.getPosition().setZ(geometry.z.value);

  if (geometry.width.present)
    box.getDimensions().setWidth(geometry.width.value);

  if (geometry.height.present)
    box.getDimensions().setHeight(geometry.height.value);

  if (geometry.depth.present)
    box.getDimensions().setDepth(geometry.depth.value);

  if (geometry.hasLocked)
    glyph.setLocked(geometry.locked);
}

bool glyphMatches(const CLGraphicalObject& glyph, const std::string& scheme, const std::string& requested)
{
  const CDataObject* object = glyph.getModelObject();

  if (object == NULL)
    return false;

  const CModelEntity* entity = dynamic_cast<const CModelEntity*>(object);

  if (entity != NULL)
    return sameId(scheme, entity->getObjectName(), entity->getSBMLId(), requested);

  const CReaction* reaction = dynamic_cast<const CReaction*>(object);

  if (reaction != NULL)
    return sameId(scheme, reaction->getObjectName(), reaction->getSBMLId(), requested);

  return false;
}

template <class Glyph>
bool applyToGlyphs(CDataVector<Glyph>& glyphs,
                   const std::string& scheme,
                   const std::string& requested,
                   const CAutolayoutGlyphGeometry& geometry)
{
  bool applied = false;

  for (size_t i = 0; i < glyphs.size(); ++i)
    {
      if (!glyphMatches(glyphs[i], scheme, requested))
        continue;

      applyGlyphGeometry(glyphs[i], geometry);
      applied = true;
    }

  return applied;
}

void applyGeometryMap(CLayout& layout,
                      const std::map<std::string, CAutolayoutGlyphGeometry>& geometry,
                      const std::string& scheme,
                      bool reportMissing,
                      int glyphKind,
                      const char* kind)
{
  for (std::map<std::string, CAutolayoutGlyphGeometry>::const_iterator it = geometry.begin();
       it != geometry.end();
       ++it)
    {
      bool applied = false;

      if (glyphKind == 0)
        applied = applyToGlyphs(layout.getListOfCompartmentGlyphs(), scheme, it->first, it->second);
      else if (glyphKind == 1)
        applied = applyToGlyphs(layout.getListOfMetaboliteGlyphs(), scheme, it->first, it->second);
      else
        applied = applyToGlyphs(layout.getListOfReactionGlyphs(), scheme, it->first, it->second);

      if (!applied && reportMissing)
        reportName(kind, it->first, false);
    }
}

void applyGeometry(CLayout& layout, const CAutolayoutOptions& options, bool reportMissing)
{
  applyGeometryMap(layout, options.compartmentGeometry, options.idScheme, reportMissing, 0, "compartment");
  applyGeometryMap(layout, options.speciesGeometry, options.idScheme, reportMissing, 1, "species");
  applyGeometryMap(layout, options.reactionGeometry, options.idScheme, reportMissing, 2, "reaction");
}

// compute bounding box, honor prespecified dimensions from options
void applyCanvas(CLayout& layout, const CAutolayoutOptions& options)
{
  const CLBoundingBox box = layout.calculateBoundingBox();
  const CLPoint& origin = box.getPosition();
  const CLDimensions& size = box.getDimensions();
  CLDimensions dimensions = layout.getDimensions();

  dimensions.setWidth(options.canvasWidth.present
                      ? options.canvasWidth.value
                      : origin.getX() + size.getWidth());

  dimensions.setHeight(options.canvasHeight.present
                       ? options.canvasHeight.value
                       : origin.getY() + size.getHeight());

  dimensions.setDepth(options.canvasDepth.present
                      ? options.canvasDepth.value
                      : origin.getZ() + size.getDepth());

  layout.setDimensions(dimensions);
}

const char* BuiltinStyles[][2] =
{
  {"simple_default", "Copasi simple style"},
  {"SBGN_default", "SBGN Default style"},
  {"default", "Blue Gradient Species"},
  {"lightBlue", "blue Species; colored modifiers"},
  {"gray_green", "Gray-Green Style"},
  {"grayStyle", "Gray Scale"},
  {"invertGrayStyle", "Dark Gray Scale"}
};

std::string builtinStyleName(const std::string& requested)
{
  for (size_t i = 0; i < sizeof(BuiltinStyles) / sizeof(BuiltinStyles[0]); ++i)
    {
      if (requested == BuiltinStyles[i][0] || requested == BuiltinStyles[i][1])
        return BuiltinStyles[i][1];
    }

  return requested;
}

CLGlobalRenderInformation* findRenderInformation(CListOfLayouts& layouts, const std::string& requested)
{
  CDataVector<CLGlobalRenderInformation>& styles = layouts.getListOfGlobalRenderInformationObjects();

  for (size_t i = 0; i < styles.size(); ++i)
    {
      if (styles[i].getName() == requested || styles[i].getKey() == requested)
        return &styles[i];
    }

  return NULL;
}

void attachRenderStyle(CDataModel& dataModel, CLayout& layout, const CAutolayoutOptions& options)
{
  if (!options.hasRenderStyle || options.renderStyle.empty())
    return;

  CListOfLayouts* layouts = dataModel.getListOfLayouts();

  if (layouts == NULL)
    return;

  CLGlobalRenderInformation* style = findRenderInformation(*layouts, options.renderStyle);

  if (style == NULL)
    {
      const std::string name = builtinStyleName(options.renderStyle);
      CDataVector<CLGlobalRenderInformation>* defaults = getDefaultStyles();

      if (defaults == NULL)
        return;

      CLGlobalRenderInformation* builtin = NULL;

      for (size_t i = 0; i < defaults->size(); ++i)
        {
          if ((*defaults)[i].getName() == name)
            {
              builtin = &(*defaults)[i];
              break;
            }
        }

      if (builtin == NULL)
        return;

      style = new CLGlobalRenderInformation(*builtin);
      layouts->addGlobalRenderInformation(style);
    }

  layout.setLastUsedRenderInformation(style->getKey());
}

struct SavedBox
{
  CLGraphicalObject* glyph;
  CLBoundingBox box;
  bool locked;
};

template <class Glyph>
void saveGlyphs(CDataVector<Glyph>& glyphs, std::vector<SavedBox>& saved)
{
  for (size_t i = 0; i < glyphs.size(); ++i)
    {
      SavedBox item;
      item.glyph = &glyphs[i];
      item.box = glyphs[i].getBoundingBox();
      item.locked = glyphs[i].isLocked();
      saved.push_back(item);
    }
}

void restoreGlyphs(const std::vector<SavedBox>& saved)
{
  for (size_t i = 0; i < saved.size(); ++i)
    {
      saved[i].glyph->setBoundingBox(saved[i].box);
      saved[i].glyph->setLocked(saved[i].locked);
    }
}

} // namespace

CLayout* CAutolayout::create(CDataModel& dataModel, const CAutolayoutOptions& options)
{
  CModel* model = dataModel.getModel();

  if (model == NULL)
    return NULL;

  ResolvedSelection selection;

  if (!resolveSelection(*model, options, selection))
    return NULL;

  CCopasiSpringLayout::Parameters parameters;
  applyParameters(parameters, options);

  std::mt19937_64 engine(options.hasSeed
                         ? options.seed
                         : static_cast<std::uint64_t>(std::random_device{}()));
  std::uniform_real_distribution<double> unit(0.0, 1.0);
  std::function<double()> uniform = [&]() {return unit(engine);};

  CLayout* layout = NULL;

  try
    {
      layout = CCopasiSpringLayout::createLayout(&dataModel,
                                                 selection.compartments.items,
                                                 selection.reactions.items,
                                                 selection.metabs.items,
                                                 selection.sideMetabs.items,
                                                 &parameters,
                                                 &uniform);

      if (layout == NULL)
        return NULL;

      applyGeometry(*layout, options, false);

      if (!runSolver(layout, parameters, options))
        {
          delete layout;
          return NULL;
        }

      applyCanvas(*layout, options);

      attachRenderStyle(dataModel, *layout, options);
      layout->setObjectName(uniqueLayoutName(*dataModel.getListOfLayouts(), options));
      dataModel.getListOfLayouts()->addLayout(layout, std::map<std::string, std::string>());
      return layout;
    }
  catch (...)
    {
      delete layout;
      return NULL;
    }
}

bool CAutolayout::apply(CLayout& layout, const CAutolayoutOptions& options)
{
  std::vector<SavedBox> saved;
  saveGlyphs(layout.getListOfCompartmentGlyphs(), saved);
  saveGlyphs(layout.getListOfMetaboliteGlyphs(), saved);
  saveGlyphs(layout.getListOfReactionGlyphs(), saved);
  saveGlyphs(layout.getListOfTextGlyphs(), saved);
  saveGlyphs(layout.getListOfGeneralGlyphs(), saved);

  const CLDimensions canvas = layout.getDimensions();
  const std::string renderKey = layout.getLastUsedRenderInformation();
  CCopasiSpringLayout::Parameters parameters;
  applyParameters(parameters, options);

  try
    {
      applyGeometry(layout, options, true);

      if (!runSolver(&layout, parameters, options))
        {
          restoreGlyphs(saved);
          layout.setDimensions(canvas);
          layout.setLastUsedRenderInformation(renderKey);
          return false;
        }

      applyCanvas(layout, options);

      CDataModel* dataModel = layout.getObjectDataModel();

      if (dataModel != NULL)
        attachRenderStyle(*dataModel, layout, options);

      return true;
    }
  catch (...)
    {
      restoreGlyphs(saved);
      layout.setDimensions(canvas);
      layout.setLastUsedRenderInformation(renderKey);
      CCopasiSpringLayout view(&layout, &parameters);
      view.finalizeState(false);
      return false;
    }
}
