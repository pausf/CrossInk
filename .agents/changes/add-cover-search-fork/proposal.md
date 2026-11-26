# add-cover-search-fork

Tracker: none
Kind: new work (not a bug)

## Ask (verbatim)

> vale me gustaria hacer una cosita que es, que desde el propio crossink busqueda yc argue diferente portadas para los libros, lo ves posible?

> busca el so y hagamos algo internet de plugin dentro del xteink sin apliacion movil, importante que se pueda seguir actualizando oficialmente

> no hay manera sin pr a crossink y poder hacerlo desde el xteink?

> hagamos el fork automatico

## Reading

A fork of uxjulia/CrossInk, published as pausf/CrossInk, for the Xteink X4 Pro:

1. On the reader, without a phone: search Open Library for a book's covers, pick one,
   download it, and use it as that book's cover.
2. OTA updates come from the fork's releases instead of upstream's.
3. A GitHub Action follows every official release: puts the fork's patch on top,
   builds, and publishes, so the reader keeps receiving each official version plus
   this feature.

Why a fork: the plugin system cannot assign a cover to an EPUB (fixed `dest_dir`,
no `/` in filenames, per-book cache is `epub_<fnv64(path)>`), and the user does not
want to depend on an upstream PR.
