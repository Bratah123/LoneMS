#ifndef LONEMS_SERVER_DATA_LIBRARY_FWD_H_
#define LONEMS_SERVER_DATA_LIBRARY_FWD_H_

namespace lonems::server {

template <typename Traits>
class DataLibrary;

class FieldDataLibrary;
struct CashShopLibraryTraits;
struct GachaponLibraryTraits;
struct RewardLibraryTraits;
struct ShopLibraryTraits;
struct StarPlanetLibraryTraits;

using CashShopLibrary = DataLibrary<CashShopLibraryTraits>;
using GachaponLibrary = DataLibrary<GachaponLibraryTraits>;
using RewardLibrary = DataLibrary<RewardLibraryTraits>;
using ShopLibrary = DataLibrary<ShopLibraryTraits>;
using StarPlanetLibrary = DataLibrary<StarPlanetLibraryTraits>;

}  // namespace lonems::server

#endif  // LONEMS_SERVER_DATA_LIBRARY_FWD_H_
