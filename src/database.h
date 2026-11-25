/*
 * database.h  --  Load and save the NCD directory database
 */

#ifndef NCD_DATABASE_H
#define NCD_DATABASE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ncd.h"

/* --------------------------------------------------------- lifecycle      */

/* Debug test flags (debug builds only) */
#if DEBUG
extern bool g_test_no_checksum;
extern bool g_test_slow_mode;
#endif

/* Get the last error message from a failed database operation. */
const char *db_get_last_error(void);

/* Allocate an empty database. */
NcdDatabase *db_create(void);

/* Increment reference count. Returns db for convenience. */
NcdDatabase *db_retain(NcdDatabase *db);

/* Decrement reference count and free if it reaches zero. */
void db_free(NcdDatabase *db);

/*
 * Convert a blob-loaded database into a fully mutable one.
 * After this call, db->is_blob is false and all per-drive arrays
 * (dirs, name_pool) are independent heap allocations.
 */
void db_make_mutable(NcdDatabase *db);

/* --------------------------------------------------------- persistence    */

/*
 * Load database from path (binary format).
 * Returns NULL on I/O or format error.
 * On success, all directory data is mapped from a single heap buffer;
 * the caller frees it with the normal db_free().
 */
NcdDatabase *db_load_binary(const char *path);

/*
 * Auto-detecting load: inspects the first 4 bytes of path to verify
 * binary format and version. Returns NULL on I/O or format error.
 */
NcdDatabase *db_load_auto(const char *path);

/*
 * Save database to path (binary format, atomic rename).
 * Returns true on success.
 */
bool db_save_binary(const NcdDatabase *db, const char *path);

/* --------------------------------------------------------- path helpers   */

/*
 * Resolve the default database path into buf (size MAX_PATH).
 * Uses %LOCALAPPDATA%\ncd.database.
 * Returns buf on success, NULL on failure.
 */
char *db_default_path(char *buf, size_t buf_size);

/*
 * Resolve the per-drive database path into buf.
 * Returns e.g. %LOCALAPPDATA%\ncd_C.database for letter 'C'.
 * letter is upper-cased automatically.
 * Returns buf on success, NULL on failure.
 */
char *db_drive_path(char letter, char *buf, size_t buf_size);

/*
 * Save exactly one drive (drive_idx) to a binary file.
 * The output file has BinFileHdr.drive_count == 1.
 * Uses the same atomic .tmp -> rename pattern as db_save_binary().
 * Returns true on success.
 */
bool db_save_binary_single(const NcdDatabase *db, int drive_idx,
                            const char *path);

/* --------------------------------------------------------- version check  */

/* Return codes for db_check_file_version */
#define DB_VERSION_ERROR       0   /* File doesn't exist or error reading */
#define DB_VERSION_OK          1   /* Version matches current */
#define DB_VERSION_MISMATCH    2   /* Version mismatch, rescan not yet skipped */
#define DB_VERSION_SKIPPED     3   /* Version mismatch, user skipped rescan    */

/*
 * Check a single database file's version.
 * 
 * Returns one of the DB_VERSION_* codes above.
 * This is a fast check that only reads the header.
 */
int db_check_file_version(const char *path);

/*
 * Information about a database file's version status.
 */
typedef struct {
    char     letter;              /* Drive letter/mount index */
    char     path[MAX_PATH];      /* Full path to database file */
    uint16_t version;             /* Version found in file (0 if unreadable) */
    bool     skipped_rescan; /* Flag from header */
    bool     is_mounted;          /* Whether drive is currently mounted */
} DbVersionInfo;

/*
 * Check all database files to find those with version mismatches.
 * 
 * Pass an array of DbVersionInfo (size at least 26) in 'out'.
 * Returns the number of entries filled (0 if all up to date).
 * 
 * For each drive letter that has a database file, checks:
 *   - If file magic is valid
 *   - If version matches NCD_BIN_VERSION
 *   - If skipped_rescan flag is set
 *   - If drive is currently mounted
 * 
 * Only returns drives that need updating (wrong version AND not skipped).
 */
int db_check_all_versions(DbVersionInfo *out, int max_entries);

/*
 * Set the skipped_rescan flag on a database file.
 * This marks the database as "user declined rescan after format change"
 * so they won't be prompted again for this drive.
 * 
 * Returns true on success.
 */
bool db_set_skipped_rescan_flag(const char *path);

/* --------------------------------------------------------- text encoding    */

/*
 * Set the text encoding mode for database I/O.
 * Valid values: NCD_TEXT_UTF8 (1) or NCD_TEXT_UTF16LE (2)
 * Default is UTF8.
 */
void db_set_text_encoding(uint8_t encoding);

/*
 * Get the current text encoding mode for database I/O.
 * Returns NCD_TEXT_UTF8 or NCD_TEXT_UTF16LE.
 */
uint8_t db_get_text_encoding(void);

/* --------------------------------------------------------- drive helpers  */

/* Add a blank DriveData for drive_letter; return pointer to it. */
DriveData *db_add_drive(NcdDatabase *db, char letter);

/* Find a DriveData by letter; return NULL if not present. */
DriveData *db_find_drive(NcdDatabase *db, char letter);

/*
 * Copy a fully-formed drive (dirs[] + name pool, verbatim) into dst as a new
 * drive.  O(dir_count) memcpy, no duplicate checks: positions -- and therefore
 * parent links -- are preserved exactly.  Returns NULL (dst unchanged) if dst
 * already has a drive with src->letter.
 */
DriveData *db_adopt_drive(NcdDatabase *dst, const DriveData *src);

/*
 * Remove a drive (and its dirs[] + name pool) from db.  Returns false if no
 * drive with that letter is present.  Pair with db_adopt_drive() to replace
 * a drive wholesale, e.g. when re-loading a per-drive file from disk.
 */
bool db_remove_drive(NcdDatabase *db, char letter);

/* Progress callback for db_load_all_drives_into: index is 1-based. */
typedef void (*DbLoadProgressFn)(char drive_letter, int index, int total, void *user_data);

/*
 * Load the per-drive database file of every drive present on this machine
 * and adopt its drives into dst.  Returns the number of files loaded.
 */
int db_load_all_drives_into(NcdDatabase *dst, DbLoadProgressFn progress, void *user_data);

/* --------------------------------------------------------- dir helpers    */

/*
 * Append a directory entry to a drive.  O(1) amortized; performs NO duplicate
 * check -- bulk scans and loads never produce duplicates, and callers that
 * insert into an existing tree (rescans, agent mkdir) look the path up with
 * db_path_index_get() first.  Returns the new id (== dir_count - 1).
 */
int db_add_dir(DriveData *drv,
               const char *name,
               int32_t     parent,
               bool        is_hidden,
               bool        is_system);

/*
 * Remove a path from the database (best-effort).
 * Returns true if the path was found and removed.
 */
bool db_remove_path(NcdDatabase *db, const char *path);

/*
 * Add one directory path (and any missing ancestors) to the database,
 * creating the drive entry if needed.  Separators are normalized and a
 * trailing separator is ignored.
 * Returns 1 if added, 0 if already present, -1 on error.
 */
int db_add_path(NcdDatabase *db, const char *path);

/*
 * Drive a full path belongs to in the database: 'A'..'Z' for Windows drive
 * paths and WSL /mnt/<x> paths, 0 for native Linux paths (and for Windows
 * paths without a drive letter).
 */
char db_path_drive_letter(const char *path);

/*
 * Reconstruct the full absolute path for a directory entry.
 * e.g. "C:\Users\Scott\Downloads"
 * Writes into buf (size NCD_MAX_PATH).  Returns buf.
 */
char *db_full_path(const DriveData *drv,
                   int              dir_index,
                   char            *buf,
                   size_t           buf_size);

/*
 * Filter a loaded database to remove directories that match exclusion patterns.
 * This should be called after loading a database to ensure excluded directories
 * from previous scans are not shown in search results.
 * 
 * Returns the number of directories removed.
 */
int db_filter_excluded(NcdDatabase *db, NcdMetadata *meta);

/* --------------------------------------------------------- group database */

#define NCD_GROUP_MAGIC    0x47474442U   /* 'G' 'G' 'D' 'B' in little-endian */
#define NCD_GROUP_VERSION  1

#define NCD_MAX_GROUPS     256

/*
 * Create a new empty group database.
 */
NcdGroupDb *db_group_create(void);

/*
 * Free a group database and all its entries.
 */
void db_group_free(NcdGroupDb *gdb);

/*
 * Add or update a group in metadata.
 * If group already exists, updates the path.
 * Returns true on success.
 */
bool db_group_set(NcdMetadata *meta, const char *name, const char *path);

/*
 * Remove a group by name from metadata.
 * Returns true if group was found and removed.
 */
bool db_group_remove(NcdMetadata *meta, const char *name);

/*
 * Look up a group by name in metadata.
 * Returns pointer to entry, or NULL if not found.
 * If multiple entries exist with the same name, returns the first one.
 */
const NcdGroupEntry *db_group_get(NcdMetadata *meta, const char *name);

/*
 * Look up all entries for a group name in metadata.
 * Fills out array with pointers to matching entries (up to max_out).
 * Returns the number of entries found (may be more than max_out).
 */
int db_group_get_all(NcdMetadata *meta, const char *name,
                     const NcdGroupEntry **out, int max_out);

/*
 * Remove a specific path from a group.
 * Returns true if entry was found and removed.
 */
bool db_group_remove_path(NcdMetadata *meta, const char *name, const char *path);

/*
 * List all groups to console from metadata.
 * Groups with multiple entries are shown with entry counts.
 */
void db_group_list(NcdMetadata *meta);

/* --------------------------------------------------------- configuration  */

/*
 * Get the path to the configuration file.
 * Returns path in buf, or NULL on failure.
 * 
 * DEPRECATED: Use db_metadata_path() instead for new code.
 * Kept for backward compatibility and migration.
 */
char *db_config_path(char *buf, size_t buf_size);

/*
 * Load configuration from disk.
 * Returns true on success, false if file doesn't exist or is corrupt.
 * On failure, fills cfg with default values.
 * 
 * DEPRECATED: Use db_metadata_load() instead for new code.
 * This function will try ncd.metadata first, then fall back to ncd.config.
 */
bool db_config_load(NcdConfig *cfg);

/*
 * Save configuration to disk.
 * Returns true on success.
 * 
 * DEPRECATED: Use db_metadata_save() instead for new code.
 * This function now saves to ncd.metadata, not ncd.config.
 */
bool db_config_save(const NcdConfig *cfg);

/*
 * Initialize config with default values.
 */
void db_config_init_defaults(NcdConfig *cfg);

/*
 * Check if configuration file exists.
 * 
 * DEPRECATED: Use db_metadata_exists() instead.
 * Returns true if either ncd.metadata or ncd.config exists.
 */
bool db_config_exists(void);

/* --------------------------------------------------------- consolidated metadata  */

/*
 * Get the path to the consolidated metadata file.
 * Returns path in buf, or NULL on failure.
 * If db_metadata_set_override() was called, returns that path instead.
 */
char *db_metadata_path(char *buf, size_t buf_size);

/*
 * Set a global override path for the metadata file.
 * This affects all subsequent db_metadata_path() calls.
 * Pass NULL to clear the override.
 */
void db_metadata_set_override(const char *path);

/*
 * Check if consolidated metadata file exists.
 */
bool db_metadata_exists(void);

/*
 * Get the path to the NCD database directory (where logs are stored).
 * Creates the directory if it doesn't exist.
 * Returns path in buf (e.g., %LOCALAPPDATA%\NCD), or NULL on failure.
 */
char *db_logs_path(char *buf, size_t buf_size);

/*
 * Create a new empty metadata container.
 * Call db_metadata_free() when done.
 */
NcdMetadata *db_metadata_create(void);

/*
 * Free a metadata container and all its contents.
 */
void db_metadata_free(NcdMetadata *meta);

/*
 * Load metadata from disk.
 * 
 * Returns metadata container on success, or NULL on failure.
 * On failure, you can still use the returned container with default values.
 */
NcdMetadata *db_metadata_load(void);

/* Number of db_metadata_load() calls in this process (diagnostics/tests). */
int db_metadata_load_call_count(void);

/*
 * Save metadata to disk (atomic rename).
 * Returns true on success.
 */
bool db_metadata_save(NcdMetadata *meta);



/* --------------------------------------------------------- enhanced heuristics  */

/*
 * Calculate heuristic score for an entry.
 * Formula: score = (frequency * 10) / (1 + (days_since_last_use / 7))
 * Higher score = more relevant result.
 */
int db_heur_calculate_score(const NcdHeurEntryV2 *entry, time_t now);

/*
 * Find a heuristics entry by search term (case-insensitive).
 * Returns index in meta->heuristics.entries, or -1 if not found.
 */
int db_heur_find(NcdMetadata *meta, const char *search);

/*
 * Find best matching heuristic entry using partial matching.
 * Returns index of best match, or -1 if no suitable match found.
 * 
 * If exact_match is not NULL, sets it to true if the search term
 * matches exactly (for priority boosting).
 */
int db_heur_find_best(NcdMetadata *meta, const char *search, bool *exact_match);

/*
 * Record a user choice in heuristics.
 * Increments frequency, updates last_used, and reorders by score.
 */
void db_heur_note_choice(NcdMetadata *meta, const char *search, const char *target);

/*
 * Get the preferred target path for a search term.
 * Returns true and fills out_path if a match is found.
 */
bool db_heur_get_preferred(NcdMetadata *meta, const char *search, 
                           char *out_path, size_t out_size);

/*
 * Get the total frequency count for a target path across all searches.
 * Returns the sum of frequency for all heuristics entries where target matches.
 */
uint32_t db_heur_get_frequency_by_target(NcdMetadata *meta, const char *target);

/*
 * Clear all heuristics entries.
 */
void db_heur_clear(NcdMetadata *meta);

/*
 * Print heuristics entries sorted by score.
 */
void db_heur_print(NcdMetadata *meta);

/* --------------------------------------------------------- exclusion list  */

/*
 * Add an exclusion pattern to the list.
 * Pattern format: [drive:][\]path with * wildcards (Windows) or [/]path with * wildcards (Linux)
 * Returns true on success, false if pattern is invalid or list is full.
 */
bool db_exclusion_add(NcdMetadata *meta, const char *pattern);

/*
 * Remove an exclusion pattern from the list.
 * Returns true if pattern was found and removed, false if not found.
 */
bool db_exclusion_remove(NcdMetadata *meta, const char *pattern);

/*
 * Check if a directory matches any exclusion pattern.
 * drive_letter: the drive containing the directory
 * dir_path: full directory path (relative to drive root)
 * Returns true if the directory should be excluded.
 */
bool db_exclusion_check(NcdMetadata *meta, char drive_letter, const char *dir_path);

/*
 * True if a full directory path, or any of its ancestors, matches an
 * exclusion pattern (the same rule db_filter_excluded applies).
 */
bool db_path_is_excluded(NcdMetadata *meta, const char *path);

/*
 * Compiled exclusion index -- the one matcher used by the scanner, the load
 * filter (db_filter_excluded) and the search-result filter.  Same answers as
 * db_exclusion_check.  With more than NCD_EXCLUSION_HASH_THRESHOLD entries,
 * literal patterns are looked up in hash sets; otherwise matching is linear.
 * The index borrows list->entries: the list must outlive the index.
 */
#define NCD_EXCLUSION_HASH_THRESHOLD 8
typedef struct NcdExclusionIndex NcdExclusionIndex;
NcdExclusionIndex *db_exclusion_index_build(const NcdExclusionList *list);  /* NULL/empty list -> valid empty index */
void db_exclusion_index_free(NcdExclusionIndex *idx);
bool db_exclusion_index_is_hashed(const NcdExclusionIndex *idx);
/* rel_path: path relative to the drive root (see db_exclusion_rel_path). */
bool db_exclusion_index_check(const NcdExclusionIndex *idx, char drive_letter, const char *rel_path);
/* Drive-relative form of an absolute path: skips "X:" (Windows) and one
 * leading separator.  Returns a pointer into full_path. */
const char *db_exclusion_rel_path(const char *full_path);

/*
 * Print all exclusion patterns.
 */
void db_exclusion_print(NcdMetadata *meta);

/*
 * Initialize default exclusion patterns (called on first run).
 */
void db_exclusion_init_defaults(NcdMetadata *meta);

/* --------------------------------------------------------- atomic rescan helpers  */

/*
 * Backup a drive's data before rescan.
 * Returns a dynamically allocated DriveData that must be freed with
 * db_drive_backup_free() when no longer needed.
 */
DriveData *db_drive_backup_create(const DriveData *src);

/*
 * Free a drive backup created by db_drive_backup_create().
 */
void db_drive_backup_free(DriveData *backup);

/*
 * Restore drive data from backup on failed rescan.
 */
void db_drive_restore_from_backup(DriveData *dst, const DriveData *backup);

/*
 * Remove a directory entry and all its descendants from a drive.
 * Rebuilds both the dirs array and the name pool.
 * Updates parent indices for all remaining entries.
 * Returns true on success.
 */
bool db_drive_remove_subtree(NcdDatabase *db, DriveData *drv, int dir_idx);

/* --------------------------------------------------------- directory history  */

/*
 * Add a directory to the history list.
 * If the path already exists in the list, it is moved to the top (position 0).
 * If the list is full, the oldest entry is discarded.
 * Returns true on success.
 */
bool db_dir_history_add(NcdMetadata *meta, const char *path, char drive);

/*
 * Get a directory from the history list by index.
 * Index 0 is the most recent, index count-1 is the oldest.
 * Returns pointer to entry, or NULL if index is out of range.
 */
const NcdDirHistoryEntry *db_dir_history_get(const NcdMetadata *meta, int index);

/*
 * Get a directory from history by display index (1-based, FIFO order).
 * Display index 1 is the oldest, display index count is the most recent.
 * Returns pointer to entry, or NULL if index is out of range (1 to count).
 */
const NcdDirHistoryEntry *db_dir_history_get_by_display_index(const NcdMetadata *meta, int display_index);

/*
 * Swap the first two entries in the history list (ping-pong).
 * Only swaps if there are at least 2 entries.
 */
void db_dir_history_swap_first_two(NcdMetadata *meta);

/*
 * Get the number of entries in the history list.
 */
int db_dir_history_count(const NcdMetadata *meta);

/*
 * Clear all history entries.
 */
void db_dir_history_clear(NcdMetadata *meta);

/*
 * Remove a single history entry by index.
 * Index 0 is the most recent entry.
 * Returns true on success, false if index is out of range.
 */
bool db_dir_history_remove(NcdMetadata *meta, int index);

/*
 * Print the directory history list (for debugging/display).
 */
void db_dir_history_print(NcdMetadata *meta);

/* --------------------------------------------------------- mutex stubs (P1.16) */

void db_lock(NcdDatabase *db);
void db_unlock(NcdDatabase *db);

/* --------------------------------------------------------- path map cache (P1.16) */

void db_invalidate_path_map(NcdDatabase *db);

/* Directory index for an absolute path, or -1.  Builds and caches the index
 * on first use (O(n)); later lookups are O(1). */
int db_path_index_get(NcdDatabase *db, const char *full_path);

/* Per-directory child lists (O(n) to build). */
typedef struct {
    int *children;
    int  child_count;
    int  child_capacity;
} DirChildren;
DirChildren *db_build_children_index(const DriveData *drv);
void db_free_children_index(DirChildren *children, int dir_count);

#ifdef __cplusplus
}
#endif

#endif /* NCD_DATABASE_H */
