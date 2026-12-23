#pragma once

#include <string>
#include <vector>

#include "network/BookOrbitCatalogClient.h"

struct BookOrbitCatalogLink;

/**
 * The one book download whose staged bytes may be on the card: the one under way, or the one
 * a failure, a reset or a flat battery left for a later download of that book to resume (see
 * BookOrbitCatalogDownload::transfer).
 */
struct BookOrbitKeptDownload {
  int64_t fileId = 0;
  std::string path;       // the book's final path; its bytes sit at the matching stage path
  std::string variant;    // the downloadVariant they were requested under
  std::string validator;  // the server's ETag for them, sent back as If-Range; empty: none
};

namespace BookOrbitCatalogListCache {

void clear();

bool loadRootSections(std::vector<BookOrbitCatalogSection>& outSections);
void saveRootSections(const std::vector<BookOrbitCatalogSection>& sections);

bool loadCatalogCounts(BookOrbitCatalogCounts& outCounts);
void saveCatalogCounts(const BookOrbitCatalogCounts& counts);

bool loadFacetPage(const std::string& sectionId, int page, BookOrbitFacetPage& outPage);
void saveFacetPage(const std::string& sectionId, int page, const BookOrbitFacetPage& pageData);

bool loadBooksPage(const BookOrbitBookQuery& query, int page, BookOrbitBookPage& outPage);
void saveBooksPage(const BookOrbitBookQuery& query, int page, const BookOrbitBookPage& pageData);

// The BookOrbit Home's link into the catalog, kept outside the listing pages too: it
// waits here while the reader restarts into the catalog.
bool saveEntryLink(const BookOrbitCatalogLink& link);
// Reads the saved link and deletes the file; false, without logging, when none is saved.
bool takeEntryLink(BookOrbitCatalogLink& outLink);
void discardEntryLink();

// The kept download's record, outside the listing pages too.
bool saveKeptDownload(const BookOrbitKeptDownload& kept);
// False, without logging, when none is saved. An unreadable record is deleted.
bool loadKeptDownload(BookOrbitKeptDownload& outKept);
void discardKeptDownload();

}  // namespace BookOrbitCatalogListCache