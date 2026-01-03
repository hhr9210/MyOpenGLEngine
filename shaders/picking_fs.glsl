#version 330 core

layout (location = 0) out uint outObjectId;

uniform int objectId;

void main()
{
    outObjectId = uint(objectId);
}
