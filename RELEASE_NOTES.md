## Dedicated Server

- Upgraded the Dedicated Server to the certified persistent-ID
  recycling system previously introduced in the Client.
- Improved protection of persistent IDs referenced by saved game data.

## Client and Server

- Updated support for StarRupture game build CL-131596.
- Added ModLoader wire compatibility support, allowing remote
  statistics synchronization between plugin releases that use
  compatible network protocols.
- Restored synchronized Client and Dedicated Server releases.
  Both packages are now version 1.5.0.

## Requirements

- ModLoader 1.25.0 or newer.
- Cross-version statistics synchronization requires ModLoader
  1.27.0 or newer on both endpoints.

Tested with ModLoader 1.28.1.