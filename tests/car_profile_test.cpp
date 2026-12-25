#include "routing/car_profile.hpp"

#include <gtest/gtest.h>

#include <map>
#include <string>

namespace routing {
namespace {

CarAccess access(const std::map<std::string, std::string>& tags) {
  return car_access([&](const char* key) -> const char* {
    const auto it = tags.find(key);
    return it == tags.end() ? nullptr : it->second.c_str();
  });
}

TEST(MaxSpeed, ParsesNumbersUnitsAndKeywords) {
  EXPECT_EQ(parse_maxspeed_kmh("50"), 50);
  EXPECT_EQ(parse_maxspeed_kmh("50 km/h"), 50);
  EXPECT_NEAR(parse_maxspeed_kmh("30 mph").value(), 48.28, 0.01);
  EXPECT_NEAR(parse_maxspeed_kmh("30mph").value(), 48.28, 0.01);
  EXPECT_EQ(parse_maxspeed_kmh("none"), 140);
  EXPECT_EQ(parse_maxspeed_kmh("walk"), 5);
}

TEST(MaxSpeed, ClampsExtremes) {
  EXPECT_EQ(parse_maxspeed_kmh("1"), 5);
  EXPECT_EQ(parse_maxspeed_kmh("9999"), 140);
}

TEST(MaxSpeed, RejectsWhatItDoesNotUnderstand) {
  for (const char* text : {"", "signals", "DE:urban", "50;30", "-50", "0", "nan",
                           "inf", "50 furlongs"}) {
    EXPECT_FALSE(parse_maxspeed_kmh(text)) << text;
  }
}

TEST(CarAccess, OrdinaryRoadIsOpenBothWays) {
  const auto a = access({{"highway", "residential"}});
  EXPECT_EQ(a.forward_kmh, 30);
  EXPECT_EQ(a.backward_kmh, 30);
}

TEST(CarAccess, RejectsNonRoads) {
  EXPECT_FALSE(access({}).drivable());
  EXPECT_FALSE(access({{"highway", "footway"}}).drivable());
  EXPECT_FALSE(access({{"highway", "construction"}}).drivable());
  EXPECT_FALSE(access({{"building", "yes"}}).drivable());
  EXPECT_FALSE(access({{"highway", "service"}, {"area", "yes"}}).drivable());
}

TEST(CarAccess, OneWayVariants) {
  for (const char* value : {"yes", "true", "1"}) {
    const auto a = access({{"highway", "primary"}, {"oneway", value}});
    EXPECT_TRUE(a.forward_kmh && !a.backward_kmh) << value;
  }
  for (const char* value : {"-1", "reverse"}) {
    const auto a = access({{"highway", "primary"}, {"oneway", value}});
    EXPECT_TRUE(!a.forward_kmh && a.backward_kmh) << value;
  }
  const auto no = access({{"highway", "primary"}, {"oneway", "no"}});
  EXPECT_TRUE(no.forward_kmh && no.backward_kmh);
  EXPECT_FALSE(access({{"highway", "primary"}, {"oneway", "reversible"}}).drivable());
}

TEST(CarAccess, ImpliedOneWay) {
  EXPECT_FALSE(access({{"highway", "motorway"}}).backward_kmh);
  EXPECT_FALSE(access({{"highway", "primary"}, {"junction", "roundabout"}}).backward_kmh);
  EXPECT_TRUE(access({{"highway", "motorway"}, {"oneway", "no"}}).backward_kmh);
}

TEST(CarAccess, DirectionalSpeedsOverrideMaxspeed) {
  const auto a = access(
      {{"highway", "primary"}, {"maxspeed", "80"}, {"maxspeed:backward", "50"}});
  EXPECT_EQ(a.forward_kmh, 80);
  EXPECT_EQ(a.backward_kmh, 50);
}

TEST(CarAccess, UnknownMaxspeedFallsBackToTheRoadType) {
  EXPECT_EQ(access({{"highway", "primary"}, {"maxspeed", "signals"}}).forward_kmh, 65);
}

TEST(CarAccess, MostSpecificAccessTagWins) {
  EXPECT_FALSE(access({{"highway", "service"}, {"access", "private"}}).drivable());
  EXPECT_FALSE(access({{"highway", "service"}, {"motor_vehicle", "no"}}).drivable());
  EXPECT_TRUE(access({{"highway", "service"}, {"access", "no"}, {"motorcar", "yes"}}).drivable());
  EXPECT_TRUE(access({{"highway", "service"}, {"access", "destination"}}).drivable());
}

}  // namespace
}  // namespace routing
