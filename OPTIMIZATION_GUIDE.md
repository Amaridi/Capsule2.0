# 🚀 Guide d'Optimisation - Atteindre >10,000 req/s

## 📊 Problèmes Actuels Identifiés

### 1. **Copies Mémoire Inutiles** ⚠️ CRITIQUE
- `build_response()` fait `memcpy` du body dans un buffer
- Puis on fait `send()` de ce buffer
- **Impact** : Double copie (fichier → buffer → socket)

### 2. **Opérations de Fichier Synchrones** ⚠️ CRITIQUE
- `stat()`, `open()`, `read_file()` sont bloquants
- Chaque requête lit le fichier depuis le disque
- **Impact** : Goulot d'étranglement majeur

### 3. **Pas de Cache** ⚠️ CRITIQUE
- Les fichiers sont lus à chaque requête
- Même fichier lu 10,000 fois = 10,000 accès disque
- **Impact** : Latence élevée, I/O disque saturé

### 4. **Allocations Mémoire Fréquentes**
- `malloc`/`free` à chaque requête
- Pas de réutilisation de buffers
- **Impact** : Fragmentation mémoire, overhead

### 5. **Date Recalculée à Chaque Requête**
- `get_date()` appelé pour chaque requête
- Parsing de date coûteux
- **Impact** : CPU overhead

---

## ✅ Solutions d'Optimisation

### 🎯 Priorité 1 : Cache en Mémoire (IMPACT MAXIMAL)

**Objectif** : Mettre en cache les fichiers fréquemment demandés en mémoire.

**Bénéfices** :
- ✅ Élimine les accès disque pour les fichiers en cache
- ✅ Réduit la latence de ~1-5ms à ~0.01ms
- ✅ Permet de gérer 10,000+ req/s facilement

**Implémentation** :
```c
// Structure de cache simple
struct file_cache_entry {
    char *path;
    char *content;
    size_t content_len;
    const char *mime_type;
    time_t last_accessed;
    struct file_cache_entry *next;
};

// Cache LRU simple (Last Recently Used)
#define MAX_CACHE_SIZE 100
#define MAX_CACHE_MEMORY (10 * 1024 * 1024) // 10MB max

static struct file_cache_entry *cache_head = NULL;
static size_t cache_memory_used = 0;
```

**Stratégie** :
- Cache les fichiers < 1MB
- LRU (Least Recently Used) pour l'éviction
- Limite de mémoire totale

---

### 🎯 Priorité 2 : Éviter les Copies Mémoire

**Problème actuel** :
```c
// build_response() fait :
memcpy(response + headers_len, body, len_body);  // Copie 1
send(fd, response, total_len, 0);                  // Copie 2 (kernel)
```

**Solution** : Envoyer headers et body séparément
```c
// Envoyer headers
send(fd, headers, headers_len, 0);

// Envoyer body directement (pas de copie)
send(fd, body, body_len, 0);
```

**Bénéfices** :
- ✅ Élimine une copie mémoire
- ✅ Réduit l'utilisation mémoire
- ✅ Améliore les performances de ~20-30%

---

### 🎯 Priorité 3 : Utiliser `sendfile()` pour Gros Fichiers

**Problème** : `read()` + `send()` = 2 copies (user → kernel)

**Solution** : `sendfile()` = 0 copie (kernel → kernel)
```c
#include <sys/sendfile.h>

// Pour fichiers > 64KB, utiliser sendfile
if (file_size > 65536) {
    int fd = open(file_path, O_RDONLY);
    sendfile(client_fd, fd, NULL, file_size);
    close(fd);
} else {
    // Utiliser cache pour petits fichiers
}
```

**Bénéfices** :
- ✅ Zero-copy pour gros fichiers
- ✅ Meilleures performances I/O
- ✅ Réduction CPU

---

### 🎯 Priorité 4 : Optimiser la Date

**Problème** : `get_date()` appelé à chaque requête

**Solution** : Cache la date, mise à jour chaque seconde
```c
static char cached_date[64];
static time_t cached_date_time = 0;

const char *get_cached_date(void) {
    time_t now = time(NULL);
    if (now != cached_date_time) {
        // Mettre à jour seulement si nouvelle seconde
        struct tm *tm_info = gmtime(&now);
        strftime(cached_date, sizeof(cached_date), 
                 "%a, %d %b %Y %H:%M:%S GMT", tm_info);
        cached_date_time = now;
    }
    return cached_date;
}
```

**Bénéfices** :
- ✅ Évite le parsing répété
- ✅ Réduction CPU overhead

---

### 🎯 Priorité 5 : Réutiliser les Buffers

**Problème** : `malloc`/`free` à chaque requête

**Solution** : Pool de buffers réutilisables
```c
// Buffer pool pour éviter malloc/free
#define BUFFER_POOL_SIZE 100
static char *buffer_pool[BUFFER_POOL_SIZE];
static int buffer_pool_index = 0;

char *get_buffer(size_t size) {
    // Réutiliser ou allouer
    if (buffer_pool[buffer_pool_index]) {
        // Réutiliser
        return buffer_pool[buffer_pool_index];
    }
    // Allouer nouveau
    return malloc(size);
}
```

**Bénéfices** :
- ✅ Réduit fragmentation mémoire
- ✅ Réduit overhead malloc/free

---

## 📈 Ordre d'Implémentation Recommandé

### Phase 1 : Cache Simple (IMPACT IMMÉDIAT)
1. ✅ Implémenter cache LRU simple
2. ✅ Cache fichiers < 1MB
3. ✅ Limite mémoire 10MB

**Résultat attendu** : **5,000-10,000 req/s** (au lieu de 200)

### Phase 2 : Optimiser Copies Mémoire
1. ✅ Envoyer headers/body séparément
2. ✅ Éliminer `memcpy` du body

**Résultat attendu** : **10,000-15,000 req/s**

### Phase 3 : Optimisations Avancées
1. ✅ `sendfile()` pour gros fichiers
2. ✅ Cache de date
3. ✅ Buffer pool

**Résultat attendu** : **15,000-20,000+ req/s**

---

## 🔧 Implémentation Rapide - Cache Simple

### Étape 1 : Créer `src/utils/cache/cache.h`

```c
#ifndef CACHE_H
#define CACHE_H

#include <stddef.h>
#include <time.h>

struct cache_entry {
    char *path;
    char *content;
    size_t content_len;
    const char *mime_type;
    time_t last_accessed;
    struct cache_entry *next;
};

// Cache functions
void cache_init(void);
void cache_destroy(void);
struct cache_entry *cache_get(const char *path);
void cache_put(const char *path, const char *content, size_t len, const char *mime_type);

#endif
```

### Étape 2 : Implémenter `src/utils/cache/cache.c`

```c
#include "cache.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define MAX_CACHE_ENTRIES 100
#define MAX_CACHE_MEMORY (10 * 1024 * 1024) // 10MB
#define MAX_CACHED_FILE_SIZE (1024 * 1024)  // 1MB max per file

static struct cache_entry *cache = NULL;
static size_t cache_memory = 0;
static int cache_count = 0;

void cache_init(void) {
    cache = NULL;
    cache_memory = 0;
    cache_count = 0;
}

void cache_destroy(void) {
    struct cache_entry *entry = cache;
    while (entry) {
        struct cache_entry *next = entry->next;
        free(entry->path);
        free(entry->content);
        free(entry);
        entry = next;
    }
    cache = NULL;
}

// Simple LRU: move to front
static void cache_make_mru(struct cache_entry *entry) {
    if (entry == cache) return;
    
    // Remove from list
    struct cache_entry *prev = cache;
    while (prev && prev->next != entry) {
        prev = prev->next;
    }
    if (prev) {
        prev->next = entry->next;
    }
    
    // Add to front
    entry->next = cache;
    cache = entry;
}

// Evict least recently used
static void cache_evict_lru(void) {
    if (!cache) return;
    
    struct cache_entry *prev = NULL;
    struct cache_entry *last = cache;
    
    while (last->next) {
        prev = last;
        last = last->next;
    }
    
    if (prev) {
        prev->next = NULL;
    } else {
        cache = NULL;
    }
    
    cache_memory -= last->content_len;
    cache_count--;
    free(last->path);
    free(last->content);
    free(last);
}

struct cache_entry *cache_get(const char *path) {
    struct cache_entry *entry = cache;
    
    while (entry) {
        if (strcmp(entry->path, path) == 0) {
            entry->last_accessed = time(NULL);
            cache_make_mru(entry);
            return entry;
        }
        entry = entry->next;
    }
    
    return NULL;
}

void cache_put(const char *path, const char *content, size_t len, const char *mime_type) {
    // Check file size
    if (len > MAX_CACHED_FILE_SIZE) {
        return; // Too large to cache
    }
    
    // Check if already cached
    if (cache_get(path)) {
        return; // Already cached
    }
    
    // Evict if needed
    while (cache_count >= MAX_CACHE_ENTRIES || 
           (cache_memory + len > MAX_CACHE_MEMORY)) {
        cache_evict_lru();
    }
    
    // Create new entry
    struct cache_entry *entry = malloc(sizeof(struct cache_entry));
    if (!entry) return;
    
    entry->path = strdup(path);
    entry->content = malloc(len);
    if (!entry->path || !entry->content) {
        free(entry->path);
        free(entry->content);
        free(entry);
        return;
    }
    
    memcpy(entry->content, content, len);
    entry->content_len = len;
    entry->mime_type = mime_type;
    entry->last_accessed = time(NULL);
    
    // Add to front
    entry->next = cache;
    cache = entry;
    
    cache_memory += len;
    cache_count++;
}
```

### Étape 3 : Utiliser le Cache dans `core_server.c`

```c
#include "../utils/cache/cache.h"

// Dans handle_read_connection, remplacer :
char *body = read_file(file_path, &body_len);

// Par :
char *body = NULL;
struct cache_entry *cached = cache_get(file_path);
if (cached) {
    // Cache hit!
    body = cached->content;
    body_len = cached->content_len;
    mime_type = cached->mime_type;
} else {
    // Cache miss - read from disk
    body = read_file(file_path, &body_len);
    if (body) {
        // Put in cache
        cache_put(file_path, body, body_len, mime_type);
    }
}
```

---

## 📊 Résultats Attendus

### Avant Optimisations
- **~200 req/s**
- Latence : ~476ms
- I/O disque : 100% saturé

### Après Cache Simple
- **5,000-10,000 req/s** ✅
- Latence : ~1-5ms
- I/O disque : Minimal (seulement cache misses)

### Après Toutes Optimisations
- **15,000-20,000+ req/s** ✅
- Latence : <1ms
- CPU : Optimisé
- Mémoire : Efficace

---

## 🎯 Commandes de Test

```bash
# Test avant optimisation
wrk -t4 -c100 -d10s http://127.0.0.1:8080/index.html

# Test après cache
wrk -t4 -c1000 -d30s http://127.0.0.1:8080/index.html

# Test C10K
wrk -t4 -c10000 -d30s http://127.0.0.1:8080/index.html
```

---

## ⚠️ Notes Importantes

1. **Cache Memory** : Surveiller l'utilisation mémoire
2. **Cache Invalidation** : Pour l'instant, pas d'invalidation (fichiers statiques)
3. **Thread Safety** : Si multi-threaded plus tard, ajouter mutex
4. **Monitoring** : Ajouter stats (hit rate, miss rate)

---

**Prochaine Étape** : Implémenter le cache simple pour un gain immédiat de performance !

