LPJfile *new_lpjfile(struct json_object *,Bool,JSON_read_filter);
LPJfile *lpjfile_item(const LPJfile *,struct json_object *);
void free_lpjfile(LPJfile *);
void json_mark_read(const LPJfile *,struct json_object *);
void json_mark_read_null(const LPJfile *,const char *);
