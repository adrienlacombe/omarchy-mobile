/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_LOOKUP_MODEL_H
#define GRIZZLY_DC9X00_LOOKUP_MODEL_H
#include "dc9x00-registry-model.h"
#include <string.h>

/* One persistent namespace shared by all competing registrations. All
 * transitions, including duplicate admission and retirement, serialize
 * with registry closure. An absent key permits no outstanding raw search.
 */
enum dc9_name_phase { DC9_RESERVED, DC9_EXPOSED, DC9_WITHDRAWN };
struct dc9_lookup {
	unsigned long long id;
	int hit;
};
struct dc9_name {
	struct dc9_registry *registry;
	unsigned long long epoch, bus, id;
	char key[64];
	enum dc9_name_phase phase;
	struct dc9_lookup searches[8];
	unsigned long long users[8];
};
struct dc9_names {
	struct dc9_names *self;
	unsigned long long serial;
	struct dc9_name slots[4];
};

static inline struct dc9_name *dc9_name_find(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id)
{
	if(!dc9_registry_valid(r,epoch) || r->uncertain || !id || r->name_id!=id ||
	   !r->names || r->names->self!=r->names)return 0;
	for(int i=0;i<4;i++) {
		struct dc9_name *s=&r->names->slots[i];
		if(s->registry==r && s->epoch==epoch && s->id==id)return s;
	}
	return 0;
}

/* Before duplicate detection. Zero refuses registration, never a miss. */
static inline unsigned long long dc9_name_reserve(struct dc9_names *table,
	struct dc9_registry *r, unsigned long long epoch, unsigned long long bus,
	const char *name)
{
	struct dc9_name *slot=0;
	char key[64]={0};
	if(!table || (table->self && table->self!=table) || table->serial==~0ULL ||
	   !dc9_registry_valid(r,epoch) || r->phase!=DC9_REG_OPEN || r->uncertain ||
	   r->name_id || (r->names && r->names!=table) || !bus || !name || !*name)return 0;
	for(unsigned i=0;name[i];i++) {
		if(i>=sizeof(key)-1)return 0;
		key[i]=name[i]=='/' ? '!' : name[i];
	}
	for(int i=0;i<4;i++) {
		struct dc9_name *s=&table->slots[i];
		if(!s->id)slot=s;
		else if(s->bus==bus && !strcmp(s->key,key))return 0;
	}
	if(!slot)return 0;
	table->self=table;
	*slot=(struct dc9_name){.registry=r,.epoch=epoch,.bus=bus,.id=++table->serial};
	memcpy(slot->key,key,sizeof(key));
	r->names=table;
	r->name_id=slot->id;
	return slot->id;
}

/* Mark possible exposure before the first kset join, even on failed add. */
static inline int dc9_name_publish(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id)
{
	struct dc9_name *s=dc9_name_find(r,epoch,id);
	if(!s || r->registration || s->phase!=DC9_RESERVED || r->phase!=DC9_REG_OPEN)return 0;
	s->phase=DC9_EXPOSED;
	return 1;
}
/* Receipt of actual withdrawal, including internal leave on add failure.
 * This never instructs the adapter to delete the object again. */
static inline int dc9_name_withdraw(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id)
{
	struct dc9_name *s=dc9_name_find(r,epoch,id);
	if(!s || r->registration || r->registered || r->cleanup.typed || r->cleanup.armed ||
	   s->phase!=DC9_EXPOSED)return 0;
	s->phase=DC9_WITHDRAWN;
	return 1;
}

static inline unsigned long long dc9_lookup_begin(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id)
{
	struct dc9_name *s=dc9_name_find(r,epoch,id);
	if(!s || r->registration || s->phase!=DC9_EXPOSED || r->phase!=DC9_REG_OPEN ||
	   r->names->serial==~0ULL)return 0;
	for(int i=0;i<8;i++)if(!s->searches[i].id)
		return s->searches[i].id=++r->names->serial;
	return 0;
}
static inline struct dc9_lookup *dc9_lookup_find(struct dc9_name *s,
	unsigned long long issuer)
{
	if(s && issuer)for(int i=0;i<8;i++)
		if(s->searches[i].id==issuer)return &s->searches[i];
	return 0;
}
/* A lookup admitted before close may still return a hit afterwards. */
static inline int dc9_lookup_hit(struct dc9_registry *r,unsigned long long epoch,
	unsigned long long id,unsigned long long issuer)
{
	struct dc9_lookup *q=dc9_lookup_find(dc9_name_find(r,epoch,id),issuer);
	if(!q || q->hit)return 0;
	q->hit=1;
	return 1;
}
/* Reserve before giving a child the pointer. Refusal leaves the issuer
 * responsible for last use. Late hits can only unwind. */
static inline unsigned long long dc9_lookup_retain(struct dc9_registry *r,
	unsigned long long epoch,unsigned long long id,unsigned long long issuer)
{
	struct dc9_name *s=dc9_name_find(r,epoch,id);
	struct dc9_lookup *q=dc9_lookup_find(s,issuer);
	if(!q || !q->hit || r->registration || s->phase!=DC9_EXPOSED || r->phase!=DC9_REG_OPEN ||
	   r->names->serial==~0ULL)return 0;
	for(int i=0;i<8;i++)if(!s->users[i])return s->users[i]=++r->names->serial;
	return 0;
}
/* After a miss or final direct use, including publication of all children. */
static inline int dc9_lookup_end(struct dc9_registry *r,unsigned long long epoch,
	unsigned long long id,unsigned long long issuer)
{
	struct dc9_lookup *q=dc9_lookup_find(dc9_name_find(r,epoch,id),issuer);
	if(!q)return 0;
	*q=(struct dc9_lookup){0};
	return 1;
}
static inline int dc9_lookup_release(struct dc9_registry *r,unsigned long long epoch,
	unsigned long long id,unsigned long long user)
{
	struct dc9_name *s=dc9_name_find(r,epoch,id);
	if(s && user)for(int i=0;i<8;i++)if(s->users[i]==user) {
		s->users[i]=0;
		return 1;
	}
	return 0;
}
static inline int dc9_name_drained(struct dc9_registry *r,unsigned long long epoch)
{
	struct dc9_name *s=dc9_name_find(r,epoch,r->name_id);
	if(!s || r->phase!=DC9_REG_CLOSING)return 0;
	for(int i=0;i<8;i++)if(s->searches[i].id || s->users[i])return 0;
	return 1;
}
static inline int dc9_name_quiet(struct dc9_registry *r,unsigned long long epoch)
{
	struct dc9_name *s=dc9_name_find(r,epoch,r->name_id);
	return s && s->phase!=DC9_EXPOSED && dc9_name_drained(r,epoch);
}
/* One publication per failed-registration epoch. Reserve its storage
 * before exposing the node. Reader debt survives activation closure and
 * is deliberately independent of the issuer drain needed to start delist.
 */
static inline int dc9_list_publish(struct dc9_registry *r, unsigned long long epoch)
{
	struct dc9_name *s=dc9_name_find(r,epoch,r->name_id);
	if(!s || r->registration || s->phase!=DC9_EXPOSED ||
	   r->phase!=DC9_REG_OPEN || r->list!=DC9_LIST_NONE)return 0;
	r->list=DC9_LIST_VISIBLE;
	return 1;
}
#endif
