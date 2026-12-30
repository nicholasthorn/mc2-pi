#include "doctest.h"
#include "utils/bench_queries.h"

namespace {
struct FakeQueries {
    bool ready = false;
    bool reset = false;
    int reads = 0;
    double duration = 1.5;
    double now() const { return ready ? 10.0 : 0.0; }
    void begin(unsigned) {}
    void end() {}
    bool available(unsigned) const { return ready; }
    bool disjoint() const { return reset; }
    double milliseconds(unsigned) { ++reads; return duration; }
};
}

TEST_CASE("GPU results belong to the submitted frame and never stall on a busy ring")
{
    FakeQueries fake;
    bench::Queries<FakeQueries, 2> queries(fake);
    queries.start(0);
    queries.change(bench::World);
    queries.change(bench::Other);
    queries.change(bench::Ui);
    queries.finish();
    queries.start(1);
    queries.finish();
    queries.start(2);
    queries.finish();
    CHECK(fake.reads == 0);
    fake.ready = true;
    queries.collect();
    CHECK(queries.results[0].total == 6.0);
    CHECK(queries.results[0].world == 1.5);
    CHECK(queries.results[0].ui == 1.5);
    CHECK(queries.results[1].total == 1.5);
    CHECK(queries.results[2].total < 0);
}

TEST_CASE("GPU disjoint invalidates pending samples and accepts later frames")
{
    FakeQueries fake;
    bench::Queries<FakeQueries, 2> queries(fake);
    queries.start(0);
    queries.finish();
    fake.reset = true;
    queries.collect();
    fake.reset = false;
    queries.start(1);
    queries.finish();
    fake.ready = true;
    queries.collect();
    CHECK(queries.results[0].total < 0);
    CHECK(queries.results[1].total == 1.5);
}
TEST_CASE("an elapsed result cannot exceed the submission to collection interval")
{
    FakeQueries fake;
    fake.duration = 1565578.0;
    bench::Queries<FakeQueries, 1> queries(fake);
    queries.start(0);
    queries.finish();
    fake.ready = true;
    queries.collect();
    CHECK(queries.results[0].total < 0);
}
