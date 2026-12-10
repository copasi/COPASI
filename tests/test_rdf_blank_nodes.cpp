#include "catch.hpp"
#include <copasi/CopasiTypes.h>
#include <copasi/MIRIAM/CRDFGraph.h>

extern std::string getTestFile(const std::string & fileName);

namespace
{
const std::string Head =
  "<rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\""
  " xmlns:dcterms=\"http://purl.org/dc/terms/\""
  " xmlns:vCard4=\"http://www.w3.org/2006/vcard/ns#\">"
  "<rdf:Description rdf:about=\"#m\"><dcterms:creator><rdf:Bag>";
const std::string Tail = "</rdf:Bag></dcterms:creator></rdf:Description></rdf:RDF>";

std::string serialize(const std::string & creators)
{
  CRDFGraph * pGraph = CRDFGraph::fromString(Head + creators + Tail);
  std::string xml = pGraph->toXmlString();
  delete pGraph;
  return xml;
}

size_t count(const std::string & text, const std::string & what)
{
  size_t n = 0;

  for (size_t pos = text.find(what); pos != std::string::npos; pos = text.find(what, pos + 1))
    ++n;

  return n;
}
}

TEST_CASE("A blank node with nothing to write is not written as a resource", "[miriam][rdf]")
{
  // COPASI writes no vCard 4 terms, so the creator's blank node has no children to write.
  std::string xml = serialize("<rdf:li rdf:parseType=\"Resource\"><vCard4:hasName rdf:parseType=\"Resource\">"
                              "<vCard4:family-name>Doe</vCard4:family-name></vCard4:hasName></rdf:li>");
  CHECK(xml.find("rdf:resource=\"CopasiId") == std::string::npos);
}

TEST_CASE("A resource whose URI is a blank node ID is not confused with the blank node", "[miriam][rdf]")
{
  // The creators as versions with the bug wrote them for vCard 4 creators: the parser names the
  // inner blank node _:CopasiId4, and the first creator refers to the resource <CopasiId4>.
  std::string xml = serialize("<rdf:li><rdf:Description rdf:resource=\"CopasiId4\"/></rdf:li>"
                              "<rdf:li><rdf:Bag><rdf:li><rdf:Bag><rdf:li rdf:resource=\"CopasiId9\"/>"
                              "</rdf:Bag></rdf:li></rdf:Bag></rdf:li>");
  CHECK(count(xml, "\"CopasiId4\"") == 1);
  CHECK(count(xml, "\"CopasiId9\"") == 1);
}

TEST_CASE("Importing creators in vCard 4 form writes no blank node IDs", "[miriam][rdf][sbml]")
{
  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm->importSBML(getTestFile("test-data/vcard4-creators.xml"), NULL));
  REQUIRE(dm->getModel() != nullptr);
  CHECK(dm->getModel()->getMiriamAnnotation().find("CopasiId") == std::string::npos);
  CRootContainer::removeDatamodel(dm);
}
