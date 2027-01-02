AM_CPPFLAGS = \
	-I$(top_srcdir)/include \
	-I$(top_srcdir)/libcnary/include

AM_CFLAGS = $(GLOBAL_CFLAGS)
AM_CXXFLAGS = $(GLOBAL_CXXFLAGS)

AM_LDFLAGS =

noinst_PROGRAMS = \
	plist_cmp \
	plist_test \
	plist_test++ \
	clone_test++ \
	assign_test++ \
	insert_test++ \
	lookup_test++ \
	remove_test++ \
	remove_node_test++ \
	integer_set_test \
	date_val_test \
	locale_real_test \
	dict_key_rename_test \
	unicode_escape_test \
	json_integer_test \
	ostep_empty_string_test \
	json_real_test \
	plist_btest \
	plist_jtest \
	plist_otest \
	xml_behavior_test \
	bplist_behavior_test

plist_cmp_SOURCES = plist_cmp.c
plist_cmp_LDADD = \
	$(top_builddir)/src/libplist-2.0.la \
	$(top_builddir)/libcnary/libcnary.la

plist_test___SOURCES = plist_test++.cpp
plist_test___LDADD = $(top_builddir)/src/libplist++-2.0.la

clone_test___SOURCES = clone_test++.cpp
clone_test___LDADD = $(top_builddir)/src/libplist++-2.0.la

assign_test___SOURCES = assign_test++.cpp
assign_test___LDADD = $(top_builddir)/src/libplist++-2.0.la $(top_builddir)/src/libplist-2.0.la

insert_test___SOURCES = insert_test++.cpp
insert_test___LDADD = $(top_builddir)/src/libplist++-2.0.la $(top_builddir)/src/libplist-2.0.la

lookup_test___SOURCES = lookup_test++.cpp
lookup_test___LDADD = $(top_builddir)/src/libplist++-2.0.la $(top_builddir)/src/libplist-2.0.la

remove_test___SOURCES = remove_test++.cpp
remove_test___LDADD = $(top_builddir)/src/libplist++-2.0.la $(top_builddir)/src/libplist-2.0.la

remove_node_test___SOURCES = remove_node_test++.cpp
remove_node_test___LDADD = $(top_builddir)/src/libplist++-2.0.la $(top_builddir)/src/libplist-2.0.la

plist_test_SOURCES = plist_test.c
plist_test_LDADD = $(top_builddir)/src/libplist-2.0.la

integer_set_test_SOURCES = integer_set.c
integer_set_test_LDADD = $(top_builddir)/src/libplist-2.0.la

date_val_test_SOURCES = date_val.c
date_val_test_LDADD = $(top_builddir)/src/libplist-2.0.la

locale_real_test_SOURCES = locale_real.c
locale_real_test_LDADD = $(top_builddir)/src/libplist-2.0.la

dict_key_rename_test_SOURCES = dict_key_rename.c
dict_key_rename_test_LDADD = $(top_builddir)/src/libplist-2.0.la

unicode_escape_test_SOURCES = unicode_escape.c
unicode_escape_test_LDADD = $(top_builddir)/src/libplist-2.0.la

json_integer_test_SOURCES = json_integer.c
json_integer_test_LDADD = $(top_builddir)/src/libplist-2.0.la

ostep_empty_string_test_SOURCES = ostep_empty_string.c
ostep_empty_string_test_LDADD = $(top_builddir)/src/libplist-2.0.la

json_real_test_SOURCES = json_real.c
json_real_test_LDADD = $(top_builddir)/src/libplist-2.0.la

plist_btest_SOURCES = plist_btest.c
plist_btest_LDADD = $(top_builddir)/src/libplist-2.0.la

plist_jtest_SOURCES = plist_jtest.c
plist_jtest_LDADD = $(top_builddir)/src/libplist-2.0.la

plist_otest_SOURCES = plist_otest.c
plist_otest_LDADD = $(top_builddir)/src/libplist-2.0.la

xml_behavior_test_SOURCES = xml_behavior_test.c
xml_behavior_test_LDADD = $(top_builddir)/src/libplist-2.0.la

bplist_behavior_test_SOURCES = bplist_behavior_test.c
bplist_behavior_test_LDADD = $(top_builddir)/src/libplist-2.0.la

TESTS = \
	date_val.test \
	locale_real.test \
	dict_key_rename.test \
	empty.test \
	small.test \
	medium.test \
	large.test \
	huge.test \
	bigarray.test \
	empty++.test \
	small++.test \
	medium++.test \
	large++.test \
	huge++.test \
	bigarray++.test \
	clone++.test \
	assign++.test \
	insert++.test \
	lookup++.test \
	remove++.test \
	remove_node++.test \
	dates.test \
	timezone1.test \
	timezone2.test \
	signedunsigned1.test \
	signedunsigned2.test \
	signedunsigned3.test \
	hex.test \
	order.test \
	recursion.test \
	entities.test \
	empty_keys.test \
	amp.test \
	invalid_attr_quote.test \
	invalid_tag.test \
	cdata.test \
	data_cdata.test \
	data_comment.test \
	offsetsize.test \
	refsize.test \
	malformed_dict.test \
	uid.test \
	real_nonfinite.test \
	cfuid_boolean.test \
	integer_set.test \
	json1.test \
	json2.test \
	json3.test \
	json-invalid-types.test \
	json-int64-min-max.test \
	json-integer.test \
	ostep_empty_string_test \
	json-real.test \
	ostep1.test \
	ostep2.test \
	ostep-strings.test \
	ostep-comments.test \
	ostep-invalid-types.test \
	unicode_escape.test \
	xml_behavior.test \
	bplist_behavior.test \
	bplist_many_refs.test \
	plistutil-streams.test

EXTRA_DIST = \
	$(TESTS) \
	data/1.plist \
	data/2.plist \
	data/3.plist \
	data/4.plist \
	data/5.plist \
	data/6.plist \
	data/7.plist \
	data/amp.plist \
	data/cdata.plist \
	data/cfuid_boolean.plist \
	data/data_cdata.plist \
	data/data_comment.plist \
	data/dictref1byte.bplist \
	data/dictref2bytes.bplist \
	data/dictref3bytes.bplist \
	data/dictref4bytes.bplist \
	data/dictref5bytes.bplist \
	data/dictref6bytes.bplist \
	data/dictref7bytes.bplist \
	data/dictref8bytes.bplist \
	data/empty_keys.plist \
	data/entities.plist \
	data/hex.plist \
	data/invalid_attr_quote.plist \
	data/invalid_tag.plist \
	data/malformed_dict.bplist \
	data/off1byte.bplist \
	data/off2bytes.bplist \
	data/off3bytes.bplist \
	data/off4bytes.bplist \
	data/off5bytes.bplist \
	data/off6bytes.bplist \
	data/off7bytes.bplist \
	data/off8bytes.bplist \
	data/offxml.plist \
	data/order.bplist \
	data/order.plist \
	data/real_nonfinite.plist \
	data/recursion.bplist \
	data/signed.bplist \
	data/signed.plist \
	data/signedunsigned.bplist \
	data/signedunsigned.plist \
	data/unsigned.bplist \
	data/unsigned.plist \
	data/uid.bplist \
	data/data.bplist \
	data/j1.json \
	data/j2.json \
	data/int64_min_max.json \
	data/o1.ostep \
	data/o2.ostep \
	data/o3.ostep \
	data/test.strings \
	data/streams.plist

TESTS_ENVIRONMENT = \
	top_srcdir=$(top_srcdir) \
	top_builddir=$(top_builddir)

clean-local:
	if test -d $(top_builddir)/test/data; then cd $(top_builddir)/test/data && rm -f *.out *.bin *.xml bplist_many_refs.test.json; fi
