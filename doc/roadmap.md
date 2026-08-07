# Roadmap

## Version 0.1

- Application-to-IDL mapping through ADL customization.
- RAII domain, publisher, subscriber, client, and server wrappers.
- Externally clocked, non-blocking periodic publication for fixed-size types.
- Installable and embeddable CMake package.

## Later versions

- Batch subscriber reads with caller-owned storage.
- Optional writer and reader loans when the active transport supports them.
- Asynchronous service dispatch and explicitly sized client pools.
- Platform-specific hard real-time setup and measurement tooling.
