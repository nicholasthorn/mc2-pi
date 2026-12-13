// tests/unit/test_pqueue_contract.cpp
//
// Tie behaviour of PriorityQueue, the A* open list. Which of several equal
// keys pops first decides which path every solve picks, so the queue must
// keep the stock order operation for operation: the newest of equal keys
// rises above an equal parent, the left child wins on equal children, and a
// node stops on an equal key.
//
// Ported from mc2-vulkan-remastered tests/unit/test_pqueue_contract.cpp
// (c5bc87466), cases HP1 to HP7, H18 and the HP6 goldens. The goldens in
// golden/pqueue_golden.h were recorded there from the stock class, so these
// cases check that our position index (19d72b2f) left the order alone. Their
// OH cases test the remaster's replacement heap, which we do not have; OH7's
// differential against a linear find is covered by test_pqueue.cpp.

#include "doctest.h"

#include <cstddef>		// pqueue.h uses NULL
#include <cstdint>

#include "pqueue.h"

#include <string>
#include <vector>

namespace
{

// The queue under test, behind the operations the A* solvers use.
struct Heap
{
	PriorityQueue q;
	explicit Heap(int capacity) { q.init(capacity); }
	int insert(int32_t key, uint32_t id)
	{
		PQNode n;
		n.key = key;
		n.id = id;
		n.row = int32_t(id & 7);
		n.col = key;
		return q.insert(n);
	}
	bool pop(PQNode& out)
	{
		if (q.isEmpty())
			return false;
		q.remove(out);
		return true;
	}
	void change(int index, int key) { q.change(index, key); }
	int find(uint32_t id) { return q.find(id); }
	int count() { return q.getNumItems(); }
	PQNode at(int index) { return *q.getItem(index); }
	void clear() { q.clear(); }
};

struct Fnv
{
	uint64_t h = 1469598103934665603ull;
	void word(uint32_t w)
	{
		for (int i = 0; i < 4; ++i)
		{
			h ^= (w >> (8 * i)) & 0xff;
			h *= 1099511628211ull;
		}
	}
};

struct Rng
{
	uint64_t s;
	explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull + 0x2545F4914F6CDD1Dull) {}
	uint32_t next()
	{
		s ^= s >> 12;
		s ^= s << 25;
		s ^= s >> 27;
		return uint32_t((s * 0x2545F4914F6CDD1Dull) >> 32);
	}
};

// HP6: one A*-shaped script. Keys 0..15 so ties dominate. The trace hashed is
// everything a solver can observe: what pop returns, what find returns, the
// heap index change was given, and at the end the array and the drain order.
uint64_t runScript(Heap& heap, uint64_t seed)
{
	Rng rng(seed);
	Fnv fnv;
	std::vector<uint32_t> live;
	uint32_t nextId = 0;
	// The first operation is always an insert: slot 0 holds the sentinel
	// only after the first sift.
	for (int op = 0; op < 200; ++op)
	{
		const uint32_t r = op == 0 ? 0 : rng.next() % 100;
		if (r < 45)
		{
			const int32_t key = int32_t(rng.next() % 16);
			++nextId;
			const int rc = heap.insert(key, nextId);
			fnv.word(uint32_t(rc));
			if (rc == 0)
				live.push_back(nextId);
		}
		else if (r < 70)
		{
			PQNode n;
			if (heap.pop(n))
			{
				fnv.word(n.id);
				fnv.word(uint32_t(n.key));
				for (std::size_t i = 0; i < live.size(); ++i)
					if (live[i] == n.id)
					{
						live.erase(live.begin() + std::ptrdiff_t(i));
						break;
					}
			}
		}
		else if (r < 90)
		{
			if (!live.empty())
			{
				const uint32_t id = live[rng.next() % live.size()];
				const int index = heap.find(id);
				fnv.word(uint32_t(index));
				const int32_t key = int32_t(rng.next() % 16);
				if (index != 0)
					heap.change(index, key);
			}
		}
		else
		{
			const uint32_t id = 1 + rng.next() % (nextId + 3);
			const int index = heap.find(id);
			fnv.word(uint32_t(index));
			if (index != 0)
				fnv.word(uint32_t(heap.at(index).key));
		}
	}
	const int n = heap.count();
	fnv.word(uint32_t(n));
	for (int i = 1; i <= n; ++i)
	{
		const PQNode node = heap.at(i);
		fnv.word(uint32_t(node.key));
		fnv.word(node.id);
	}
	PQNode out;
	while (heap.pop(out))
	{
		fnv.word(out.id);
		fnv.word(uint32_t(out.key));
	}
	return fnv.h;
}

// HP2/HP3: small readable scripts. Ops: iK.ID insert key K id ID; p pop;
// cK.ID change the item with id ID to key K (through find); f.ID find. The
// result lists every pop as id:key and every find as fID=index.
std::string runOps(Heap& heap, const char* ops)
{
	std::string out;
	std::string tok;
	auto flush = [&]() {
		if (tok.empty())
			return;
		if (tok == "p")
		{
			PQNode n;
			if (heap.pop(n))
				out += std::to_string(n.id) + ":" + std::to_string(n.key) + " ";
			else
				out += "empty ";
		}
		else if (tok[0] == 'i')
		{
			const std::size_t dot = tok.find('.');
			heap.insert(std::stoi(tok.substr(1, dot - 1)), uint32_t(std::stoul(tok.substr(dot + 1))));
		}
		else if (tok[0] == 'c')
		{
			const std::size_t dot = tok.find('.');
			const int key = std::stoi(tok.substr(1, dot - 1));
			const int index = heap.find(uint32_t(std::stoul(tok.substr(dot + 1))));
			if (index != 0)
				heap.change(index, key);
		}
		else if (tok[0] == 'f')
		{
			const std::size_t dot = tok.find('.');
			const std::string id = tok.substr(dot + 1);
			out += "f" + id + "=" + std::to_string(heap.find(uint32_t(std::stoul(id)))) + " ";
		}
		tok.clear();
	};
	for (const char* c = ops; *c; ++c)
	{
		if (*c == ' ')
			flush();
		else
			tok += *c;
	}
	flush();
	return out;
}

struct Hp2Case
{
	const char* name;
	const char* ops;
};

// Every script ends by draining the heap, so the pop order of the ties is the observable.
const Hp2Case kHp2Cases[] = {
	{"equal5", "i7.1 i7.2 i7.3 i7.4 i7.5 p p p p p"},
	{"equal_interleaved", "i5.1 i5.2 p i5.3 i5.4 p i5.5 p p p"},
	{"equal_with_others", "i7.1 i3.2 i7.3 i3.4 i7.5 i1.6 i7.7 p p p p p p p"},
	{"equal20", "i3.1 i3.2 i3.3 i3.4 i3.5 i3.6 i3.7 i3.8 i3.9 i3.10 i3.11 i3.12 i3.13 i3.14 i3.15 i3.16 i3.17 i3.18 i3.19 i3.20 p p p p p p p p p p p p p p p p p p p p"},
	{"change_down_to_tie", "i2.1 i4.2 i4.3 i6.4 c4.1 p p p p"},
	{"change_up_to_tie", "i4.1 i4.2 i4.3 i6.4 c4.4 p p p p"},
	{"change_same_key", "i4.1 i4.2 i4.3 c4.2 p p p"},
	{"change_up_past_ties", "i5.1 i5.2 i5.3 i9.4 i9.5 c5.5 p p p p p"},
	{"find_positions", "i5.10 i3.11 i8.12 f.10 f.11 f.12 f.13 p f.10 f.11 f.12"},
	{"duplicate_ids", "i4.7 i4.7 i2.7 p p p f.7"},
};

#include "golden/pqueue_golden.h"

} // namespace

TEST_SUITE("pqueue_contract")
{

TEST_CASE("HP1 the smallest key pops first")
{
	Heap h(20);
	for (int k : {5, 3, 8, 1, 9, 2})
		h.insert(k, uint32_t(100 + k));
	PQNode n;
	std::vector<int> keys;
	while (h.pop(n))
		keys.push_back(n.key);
	CHECK(keys == std::vector<int>{1, 2, 3, 5, 8, 9});
	CHECK(h.count() == 0);
}

TEST_CASE("HP2 and HP3 tie order and change on ties: the stock pop order")
{
	REQUIRE(sizeof(kHp2Expect) / sizeof(kHp2Expect[0]) == sizeof(kHp2Cases) / sizeof(kHp2Cases[0]));
	int i = 0;
	for (const Hp2Case& c : kHp2Cases)
	{
		Heap h(64);
		INFO(c.name);
		CHECK(runOps(h, c.ops) == std::string(kHp2Expect[i]));
		++i;
	}
}

TEST_CASE("HP2 the NEWEST of equal keys rises above an equal parent (upHeap moves on >=)")
{
	Heap h(10);
	h.insert(7, 1);
	h.insert(7, 2);
	CHECK(h.at(1).id == 2);
	CHECK(h.at(2).id == 1);
}

TEST_CASE("HP4 find returns the heap index of the first match, or 0")
{
	Heap h(10);
	h.insert(5, 10);
	h.insert(3, 11);
	CHECK(h.find(11) == 1);
	CHECK(h.find(10) == 2);
	CHECK(h.find(99) == 0);
	// Slot 0 carries the sentinel id 0xFFFFFFFF after the first sift; a
	// search for it answers 0, the same as "absent".
	CHECK(h.find(0xFFFFFFFFu) == 0);
}

TEST_CASE("HP5 clear zeroes the count and the queue is reusable")
{
	Heap h(10);
	h.insert(5, 1);
	h.insert(4, 2);
	h.clear();
	CHECK(h.count() == 0);
	CHECK(h.q.isEmpty());
	h.insert(9, 3);
	h.insert(8, 4);
	PQNode n;
	REQUIRE(h.pop(n));
	CHECK(n.id == 4);
}

TEST_CASE("HP7 a queue sized for 4 nodes holds 5 (one slot past the size, as stock)")
{
	Heap h(4);
	for (uint32_t i = 1; i <= 5; ++i)
		CHECK(h.insert(int32_t(10 - i), i) == 0);
	CHECK(h.count() == 5);
	// The stock queue wrote the sixth past its buffer; ours refuses it.
	CHECK(h.insert(1, 6) == 1);
	CHECK(h.count() == 5);
	PQNode n;
	REQUIRE(h.pop(n));
	CHECK(n.key == 5);
}

TEST_CASE("HP7 the 5001 nodes the stock 5000-slot open list held fit")
{
	Heap h(5000);
	for (uint32_t i = 1; i <= 5001; ++i)
		CHECK(h.insert(int32_t(6000 - i), i) == 0);
	CHECK(h.count() == 5001);
	PQNode n;
	REQUIRE(h.pop(n));
	CHECK(n.key == 6000 - 5001);
	CHECK(n.id == 5001);
}

TEST_CASE("H18 change() takes a HEAP INDEX: handing it the item's id re-keys whichever node sits in that slot")
{
	// GlobalMap::propogateCost once passed a door id where it had to pass
	// find(door) (remaster, H18). The contract is stated here.
	auto popOrder = [](bool useIndex) {
		Heap h(20);
		h.insert(5, 3); // key 5, id 3 -> heap slot 1
		h.insert(6, 1); // key 6, id 1 -> slot 2
		h.insert(7, 2); // key 7, id 2 -> slot 3
		// Intent: raise the key of the item with id 2 (slot 3) to 99.
		h.change(useIndex ? h.find(2) : 2, 99);
		std::vector<uint32_t> ids;
		PQNode n;
		while (h.pop(n))
			ids.push_back(n.id);
		return ids;
	};
	CHECK(popOrder(true) == std::vector<uint32_t>{3, 1, 2});
	CHECK(popOrder(false) == std::vector<uint32_t>{3, 2, 1});
}

TEST_CASE("HP6 golden scripts: 2000 random A*-shaped scripts reproduce the stock hashes")
{
	REQUIRE(sizeof(kHp6Hashes) / sizeof(kHp6Hashes[0]) == 2000);
	int mismatches = 0;
	for (uint64_t seed = 0; seed < 2000; ++seed)
	{
		Heap h(300);
		if (runScript(h, seed) != kHp6Hashes[seed])
			++mismatches;
	}
	CHECK(mismatches == 0);
}

} // TEST_SUITE
